// mOS — overlay Swift do CreateMLComponents (onda 11): o que pede MLShapedArray. Regressão linear e regressão logística
// (LinearRegressor, LogisticRegressionClassifier e os modelos), SlidingWindows, AnnotatedBatch, Reshaper,
// ColumnConcatenator e ModelCompatibilityError. O treino é na CPU: mínimos quadrados com penalidade L2 resolvidos pelas
// equações normais; com L1, gradiente proximal; a logística por Newton (L2) ou gradiente proximal (L1), com os atributos
// padronizados quando scaleFeatures. Os coeficientes saem na escala original, com o termo constante no fim, como no
// macOS; na logística a primeira classe em ordem é a referência e cada outra tem (atributos + 1) coeficientes.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData
import CoreML

// MARK: - álgebra densa

/// resolve A x = b (n×n, por linhas) por eliminação de Gauss com pivô parcial; nil se A é singular
internal func _cmlcResolver(_ a: [Double], _ b: [Double], _ n: Int) -> [Double]? {
    var m = a, v = b
    for c in 0..<n {
        var p = c
        for r in (c + 1)..<Swift.max(c + 1, n) where Swift.abs(m[r * n + c]) > Swift.abs(m[p * n + c]) { p = r }
        if Swift.abs(m[p * n + c]) < 1e-12 { return nil }
        if p != c {
            for k in 0..<n { m.swapAt(c * n + k, p * n + k) }
            v.swapAt(c, p)
        }
        let piv = m[c * n + c]
        for r in (c + 1)..<Swift.max(c + 1, n) {
            let f = m[r * n + c] / piv
            if f == 0 { continue }
            for k in c..<n { m[r * n + k] -= f * m[c * n + k] }
            v[r] -= f * v[c]
        }
    }
    var x = [Double](repeating: 0, count: n)
    for r in stride(from: n - 1, through: 0, by: -1) {
        var s = v[r]
        for k in (r + 1)..<Swift.max(r + 1, n) { s -= m[r * n + k] * x[k] }
        x[r] = s / m[r * n + r]
    }
    return x
}

internal func _cmlcSuave(_ x: Double, _ t: Double) -> Double {
    x > t ? x - t : (x < -t ? x + t : 0)
}

/// os atributos em linhas de Double, conferindo que todos têm o mesmo número de escalares
internal func _cmlcLinhas<Scalar, A>(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, A>], _ op: String) throws -> ([[Double]], Int)
    where Scalar: MLShapedArrayScalar & BinaryFloatingPoint {
    guard let primeiro = itens.first else { throw PipelineDataError.emptyInput(operation: op) }
    let d = primeiro.feature.scalarCount
    var linhas: [[Double]] = []
    linhas.reserveCapacity(itens.count)
    for it in itens {
        guard it.feature.scalarCount == d else {
            throw PipelineDataError.incompatibleShape(it.feature.shape, debugDescription: "Expected input to have shape \(primeiro.feature.shape) but got \(it.feature.shape).")
        }
        linhas.append(it.feature.scalars.map { Double($0) })
    }
    return (linhas, d)
}

/// média e desvio de cada coluna (desvio 1 quando a coluna é constante ou quando não há padronização)
internal struct _CMLCEscala {
    var media: [Double]
    var desvio: [Double]

    init(_ x: [[Double]], _ d: Int, ativa: Bool) {
        media = [Double](repeating: 0, count: d)
        desvio = [Double](repeating: 1, count: d)
        guard ativa, !x.isEmpty else { return }
        let n = Double(x.count)
        for l in x { for j in 0..<d { media[j] += l[j] } }
        for j in 0..<d { media[j] /= n }
        var v = [Double](repeating: 0, count: d)
        for l in x { for j in 0..<d { let e = l[j] - media[j]; v[j] += e * e } }
        for j in 0..<d { let s = (v[j] / n).squareRoot(); desvio[j] = s > 1e-12 ? s : 1 }
    }

    func aplicar(_ l: [Double]) -> [Double] { (0..<l.count).map { (l[$0] - media[$0]) / desvio[$0] } }

    /// coeficientes [w..., b] na escala padronizada para a escala original
    func desfazer(_ c: [Double]) -> [Double] {
        let d = media.count
        var o = [Double](repeating: 0, count: d + 1)
        var b = c[d]
        for j in 0..<d {
            o[j] = c[j] / desvio[j]
            b -= c[j] * media[j] / desvio[j]
        }
        o[d] = b
        return o
    }

    /// o inverso de desfazer (para continuar um treino a partir de um modelo)
    func refazer(_ c: [Double]) -> [Double] {
        let d = media.count
        var o = [Double](repeating: 0, count: d + 1)
        var b = c[d]
        for j in 0..<d {
            o[j] = c[j] * desvio[j]
            b += c[j] * media[j]
        }
        o[d] = b
        return o
    }
}

internal struct _CMLCPenalidades {
    var l1: Double
    var l2: Double
    var iteracoes: Int
    var passo: Double
    var limiar: Double
    var paradaAntecipada: Int
    var escala: Bool
}

// MARK: - regressão linear

internal func _cmlcPrever(_ c: [Double], _ l: [Double]) -> Double {
    var s = c[l.count]
    for j in 0..<l.count { s += c[j] * l[j] }
    return s
}

internal func _cmlcErros(_ c: [Double], _ x: [[Double]], _ y: [Double]) -> (rmse: Double, max: Double) {
    guard !x.isEmpty else { return (0, 0) }
    var q = 0.0, m = 0.0
    for (l, alvo) in zip(x, y) {
        let e = _cmlcPrever(c, l) - alvo
        q += e * e
        m = Swift.max(m, Swift.abs(e))
    }
    return ((q / Double(x.count)).squareRoot(), m)
}

/// mínimos quadrados com L2 (o termo constante não é penalizado); com L1, gradiente proximal a partir de `inicio`
internal func _cmlcAjustarLinear(_ x0: [[Double]], _ y: [Double], _ d: Int, _ p: _CMLCPenalidades, inicio: [Double]?,
                                 validacao: ([[Double]], [Double])?, origem: String, _ h: EventHandler?) throws -> [Double] {
    // as penalidades valem sobre a soma das perdas (Σ e² + λ₂‖w‖² + λ₁‖w‖₁); aqui a perda é a média
    var p = p
    p.l2 /= Double(Swift.max(1, x0.count))
    p.l1 /= Double(Swift.max(1, x0.count))
    let esc = _CMLCEscala(x0, d, ativa: p.escala)
    let x = x0.map { esc.aplicar($0) }
    let n = Double(x.count)
    let k = d + 1
    func relatar(_ it: Int, _ total: Int, _ c: [Double]) {
        let orig = esc.desfazer(c)
        let t = _cmlcErros(orig, x0, y)
        var m: [MetricsKey: any Sendable] = [.trainingError: t.rmse, .trainingMaximumError: t.max]
        if let v = validacao, !v.0.isEmpty {
            let e = _cmlcErros(orig, v.0, v.1)
            m[.validationError] = e.rmse
            m[.validationMaximumError] = e.max
        }
        _cmlcProgresso(origem, it, total, h, m)
    }
    var c = inicio.map { esc.refazer($0) } ?? [Double](repeating: 0, count: k)
    if p.l1 == 0 {
        // (XᵀX/n + λI) c = Xᵀy/n
        var a = [Double](repeating: 0, count: k * k), b = [Double](repeating: 0, count: k)
        for (l, alvo) in zip(x, y) {
            for i in 0..<k {
                let xi = i < d ? l[i] : 1
                b[i] += xi * alvo / n
                for j in 0..<k { a[i * k + j] += xi * (j < d ? l[j] : 1) / n }
            }
        }
        for i in 0..<d { a[i * k + i] += p.l2 }
        guard let s = _cmlcResolver(a, b, k) else { throw OptimizationError.numericUnderflow }
        if s.contains(where: { !$0.isFinite }) { throw OptimizationError.numericOverflow }
        c = s
        relatar(1, Swift.max(1, p.iteracoes), c)
        return esc.desfazer(c)
    }
    // gradiente proximal com passo por busca em linha
    func perda(_ c: [Double]) -> Double {
        var s = 0.0
        for (l, alvo) in zip(x, y) { let e = _cmlcPrever(c, l) - alvo; s += e * e }
        var r = 0.0
        for j in 0..<d { r += c[j] * c[j] }
        return s / (2 * n) + p.l2 / 2 * r
    }
    var passo = Swift.max(p.passo, 1e-6)
    var melhor = Double.infinity, semMelhora = 0
    for it in 1...Swift.max(1, p.iteracoes) {
        var g = [Double](repeating: 0, count: k)
        for (l, alvo) in zip(x, y) {
            let e = _cmlcPrever(c, l) - alvo
            for j in 0..<d { g[j] += e * l[j] / n }
            g[d] += e / n
        }
        for j in 0..<d { g[j] += p.l2 * c[j] }
        let f0 = perda(c)
        var novo = c
        while true {
            for j in 0..<k { novo[j] = c[j] - passo * g[j] }
            for j in 0..<d { novo[j] = _cmlcSuave(novo[j], passo * p.l1) }
            var q = 0.0, dd = 0.0
            for j in 0..<k { let dj = novo[j] - c[j]; q += g[j] * dj; dd += dj * dj }
            if perda(novo) <= f0 + q + dd / (2 * passo) || passo < 1e-12 { break }
            passo /= 2
        }
        var mudanca = 0.0
        for j in 0..<k { mudanca = Swift.max(mudanca, Swift.abs(novo[j] - c[j])) }
        c = novo
        relatar(it, p.iteracoes, c)
        if c.contains(where: { !$0.isFinite }) { throw OptimizationError.numericOverflow }
        if mudanca < p.limiar * 1e-3 { break }
        if let v = validacao, !v.0.isEmpty, p.paradaAntecipada > 0 {
            let e = _cmlcErros(esc.desfazer(c), v.0, v.1).rmse
            if e < melhor - 1e-12 { melhor = e; semMelhora = 0 } else { semMelhora += 1 }
            if semMelhora >= p.paradaAntecipada { break }
        }
        passo *= 2
    }
    return esc.desfazer(c)
}

// MARK: - regressão logística

/// logits [0, z₁, ..., z_{K-1}] de uma linha; a primeira classe é a referência
internal func _cmlcLogits(_ c: [Double], _ l: [Double], _ classes: Int) -> [Double] {
    let k = l.count + 1
    var z = [Double](repeating: 0, count: classes)
    for m in 1..<Swift.max(1, classes) {
        var s = c[(m - 1) * k + l.count]
        for j in 0..<l.count { s += c[(m - 1) * k + j] * l[j] }
        z[m] = s
    }
    return z
}

internal func _cmlcAcuracia(_ c: [Double], _ x: [[Double]], _ y: [Int], _ classes: Int) -> Double {
    guard !x.isEmpty else { return 0 }
    var ok = 0
    for (l, alvo) in zip(x, y) {
        let z = _cmlcLogits(c, l, classes)
        var best = 0
        for m in 1..<classes where z[m] > z[best] { best = m }
        if best == alvo { ok += 1 }
    }
    return Double(ok) / Double(x.count)
}

/// coeficientes [(K-1) × (d+1)], na escala original
internal func _cmlcAjustarLogistica(_ x0: [[Double]], _ y: [Int], _ d: Int, _ classes: Int, _ p: _CMLCPenalidades, inicio: [Double]?,
                                    validacao: ([[Double]], [Int])?, origem: String, _ h: EventHandler?) throws -> [Double] {
    var p = p
    p.l2 /= Double(Swift.max(1, x0.count))
    p.l1 /= Double(Swift.max(1, x0.count))
    let esc = _CMLCEscala(x0, d, ativa: p.escala)
    let x = x0.map { esc.aplicar($0) }
    let n = Double(x.count)
    let k = d + 1
    let total = (classes - 1) * k
    func blocos(_ c: [Double], _ f: (_ c: [Double]) -> [Double]) -> [Double] {
        var o: [Double] = []
        for m in 0..<(classes - 1) { o += f(Array(c[(m * k)..<((m + 1) * k)])) }
        return o
    }
    var c = inicio.map { blocos($0, esc.refazer) } ?? [Double](repeating: 0, count: total)
    func perda(_ c: [Double]) -> Double {
        var s = 0.0
        for (l, alvo) in zip(x, y) {
            let z = _cmlcLogits(c, l, classes)
            let mx = z.max() ?? 0
            s += mx + Foundation.log(z.reduce(0) { $0 + Foundation.exp($1 - mx) }) - z[alvo]
        }
        var r = 0.0
        for m in 0..<(classes - 1) { for j in 0..<d { r += c[m * k + j] * c[m * k + j] } }
        return s / n + p.l2 / 2 * r
    }
    func gradiente(_ c: [Double]) -> [Double] {
        var g = [Double](repeating: 0, count: total)
        for (l, alvo) in zip(x, y) {
            let pr = _cmlcSoftmax(_cmlcLogits(c, l, classes))
            for m in 1..<classes {
                let e = pr[m] - (alvo == m ? 1 : 0)
                for j in 0..<d { g[(m - 1) * k + j] += e * l[j] / n }
                g[(m - 1) * k + d] += e / n
            }
        }
        for m in 0..<(classes - 1) { for j in 0..<d { g[m * k + j] += p.l2 * c[m * k + j] } }
        return g
    }
    func relatar(_ it: Int) {
        let orig = blocos(c, esc.desfazer)
        var mt: [MetricsKey: any Sendable] = [.trainingAccuracy: _cmlcAcuracia(orig, x0, y, classes)]
        if let v = validacao, !v.0.isEmpty { mt[.validationAccuracy] = _cmlcAcuracia(orig, v.0, v.1, classes) }
        _cmlcProgresso(origem, it, p.iteracoes, h, mt)
    }
    var melhor = Double.infinity, semMelhora = 0
    var passo = Swift.max(p.passo, 1e-6)
    let newton = p.l1 == 0 && total <= 512
    for it in 1...Swift.max(1, p.iteracoes) {
        let g = gradiente(c)
        let f0 = perda(c)
        var novo = c
        if newton {
            // hessiana do log-verossimilhança multinomial + L2 (+ um pouco no termo constante para não ser singular)
            var hm = [Double](repeating: 0, count: total * total)
            for l in x {
                let pr = _cmlcSoftmax(_cmlcLogits(c, l, classes))
                for a in 1..<classes {
                    for b in 1..<classes {
                        let w = (a == b ? pr[a] * (1 - pr[a]) : -pr[a] * pr[b]) / n
                        if w == 0 { continue }
                        for i in 0..<k {
                            let xi = i < d ? l[i] : 1
                            let base = ((a - 1) * k + i) * total + (b - 1) * k
                            for j in 0..<k { hm[base + j] += w * xi * (j < d ? l[j] : 1) }
                        }
                    }
                }
            }
            for m in 0..<(classes - 1) {
                for j in 0..<k { hm[(m * k + j) * total + m * k + j] += (j < d ? p.l2 : 0) + 1e-8 }
            }
            guard let dir = _cmlcResolver(hm, g, total) else { throw OptimizationError.numericUnderflow }
            // busca em linha (Armijo) no passo de Newton
            var t = 1.0
            var q = 0.0
            for j in 0..<total { q += g[j] * dir[j] }
            while true {
                for j in 0..<total { novo[j] = c[j] - t * dir[j] }
                if perda(novo) <= f0 - 1e-4 * t * q || t < 1e-10 { break }
                t /= 2
            }
        } else {
            while true {
                for j in 0..<total { novo[j] = c[j] - passo * g[j] }
                for m in 0..<(classes - 1) { for j in 0..<d { novo[m * k + j] = _cmlcSuave(novo[m * k + j], passo * p.l1) } }
                var q = 0.0, dd = 0.0
                for j in 0..<total { let dj = novo[j] - c[j]; q += g[j] * dj; dd += dj * dj }
                if perda(novo) <= f0 + q + dd / (2 * passo) || passo < 1e-12 { break }
                passo /= 2
            }
            passo *= 2
        }
        if novo.contains(where: { !$0.isFinite }) { throw OptimizationError.numericOverflow }
        var norma = 0.0
        for j in 0..<total { norma = Swift.max(norma, Swift.abs(novo[j] - c[j])) }
        c = novo
        relatar(it)
        if norma < p.limiar * 1e-3 { break }
        if let v = validacao, !v.0.isEmpty, p.paradaAntecipada > 0 {
            let orig = blocos(c, esc.desfazer)
            var vl = 0.0
            for (l, alvo) in zip(v.0, v.1) {
                let z = _cmlcLogits(orig, l, classes)
                let mx = z.max() ?? 0
                vl += mx + Foundation.log(z.reduce(0) { $0 + Foundation.exp($1 - mx) }) - z[alvo]
            }
            if vl < melhor - 1e-12 { melhor = vl; semMelhora = 0 } else { semMelhora += 1 }
            if semMelhora >= p.paradaAntecipada { break }
        }
    }
    return blocos(c, esc.desfazer)
}

// MARK: - LinearRegressorModel

public struct LinearRegressorModel<Scalar>: Regressor where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Input = MLShapedArray<Scalar>
    public typealias Output = Scalar

    internal var _coeficientes: [Scalar]

    public var featureCount: Int { _coeficientes.isEmpty ? -1 : _coeficientes.count - 1 }
    public var coefficients: [Scalar] { _coeficientes }

    public init(coefficients: some Sequence<Scalar>) {
        _coeficientes = Array(coefficients)
    }

    public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> Scalar {
        guard input.scalarCount == featureCount else {
            throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "Expected input to have shape [\(Swift.max(0, featureCount))] but got \(input.shape).")
        }
        return Scalar(_cmlcPrever(_coeficientes.map { Double($0) }, input.scalars.map { Double($0) }))
    }
}

extension LinearRegressorModel: Sendable where Scalar: Sendable {}

internal struct _CMLCCoeficientes<Scalar: Codable>: Codable {
    var coefficients: [Scalar]
}

internal struct _CMLCOtimizador: Codable {
    var iterations: Int
}

// MARK: - LinearRegressor

public struct LinearRegressor<Scalar>: SupervisedEstimator where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Transformer = LinearRegressorModel<Scalar>
    public typealias Annotation = Scalar

    public var configuration: LinearRegressor<Scalar>.Configuration

    public init(configuration: LinearRegressor<Scalar>.Configuration = Configuration()) {
        self.configuration = configuration
    }

    internal var _penalidades: _CMLCPenalidades {
        _CMLCPenalidades(l1: configuration.l1Penalty, l2: configuration.l2Penalty, iteracoes: configuration.maximumIterations,
                         passo: configuration.stepSize, limiar: configuration.convergenceThreshold,
                         paradaAntecipada: configuration.earlyStopIterationCount, escala: configuration.scaleFeatures)
    }

    internal func _ajustar(_ treino: [AnnotatedFeature<MLShapedArray<Scalar>, Scalar>], _ val: [AnnotatedFeature<MLShapedArray<Scalar>, Scalar>]?,
                           inicio: LinearRegressorModel<Scalar>?, _ h: EventHandler?) throws -> LinearRegressorModel<Scalar> {
        let (x, d) = try _cmlcLinhas(treino, "fitted")
        var v: ([[Double]], [Double])?
        if let val, !val.isEmpty {
            let (xv, dv) = try _cmlcLinhas(val, "fitted")
            guard dv == d else {
                throw PipelineDataError.incompatibleShape(val[0].feature.shape, debugDescription: "Expected input to have shape \(treino[0].feature.shape) but got \(val[0].feature.shape).")
            }
            v = (xv, val.map { Double($0.annotation) })
        }
        let ini = inicio.flatMap { $0.featureCount == d ? $0._coeficientes.map { Double($0) } : nil }
        let c = try _cmlcAjustarLinear(x, treino.map { Double($0.annotation) }, d, _penalidades, inicio: ini, validacao: v,
                                       origem: "LinearRegressor", h)
        return LinearRegressorModel(coefficients: c.map { Scalar($0) })
    }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> LinearRegressorModel<Scalar>
        where Input: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Scalar> {
        try _ajustar(Array(input), nil, inicio: nil, eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> LinearRegressorModel<Scalar>
        where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Scalar>,
        Validation.Element == AnnotatedFeature<MLShapedArray<Scalar>, Scalar> {
        try _ajustar(Array(input), Array(validation), inicio: nil, eventHandler)
    }

    public func encode(_ transformer: LinearRegressorModel<Scalar>, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(_CMLCCoeficientes(coefficients: transformer._coeficientes.map { Double($0) }))
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> LinearRegressorModel<Scalar> {
        let d = try decoder.decode(_CMLCCoeficientes<Double>.self)
        return LinearRegressorModel(coefficients: d.coefficients.map { Scalar($0) })
    }
}

extension LinearRegressor: UpdatableSupervisedEstimator {
    public func makeTransformer() -> LinearRegressorModel<Scalar> {
        LinearRegressorModel(coefficients: [Scalar]())
    }

    /// continua o treino a partir do modelo dado (o modelo vazio de makeTransformer começa do zero)
    public func update<InputSequence>(_ transformer: inout LinearRegressor<Scalar>.Transformer, with input: InputSequence, eventHandler: EventHandler?) async throws
        where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<MLShapedArray<Scalar>, Scalar> {
        transformer = try _ajustar(Array(input), nil, inicio: transformer, eventHandler)
    }

    public func encodeWithOptimizer(_ transformer: LinearRegressorModel<Scalar>, to encoder: inout any EstimatorEncoder) throws {
        try encode(transformer, to: &encoder)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterations))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> LinearRegressorModel<Scalar> {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension LinearRegressor: Sendable where Scalar: Sendable {}

extension LinearRegressor {
    public struct Configuration: Hashable, Codable, Sendable {
        public var l2Penalty: Double = 0.01
        public var l1Penalty: Double = 0
        public var maximumIterations: Int = 25
        public var stepSize: Double = 1
        public var convergenceThreshold: Double = 0.01
        public var earlyStopIterationCount: Int = 10
        public var scaleFeatures: Bool = true
        internal var _optimizationStrategy: OptimizationStrategy = .automatic

        public var optimizationStrategy: OptimizationStrategy {
            get { _optimizationStrategy }
            set { _optimizationStrategy = newValue }
        }

        public init() {}

        private enum CodingKeys: String, CodingKey {
            case l2Penalty, l1Penalty, maximumIterations, stepSize, convergenceThreshold, earlyStopIterationCount, scaleFeatures, _optimizationStrategy
        }

        public static func == (a: LinearRegressor<Scalar>.Configuration, b: LinearRegressor<Scalar>.Configuration) -> Bool {
            a.l2Penalty == b.l2Penalty && a.l1Penalty == b.l1Penalty && a.maximumIterations == b.maximumIterations && a.stepSize == b.stepSize
                && a.convergenceThreshold == b.convergenceThreshold && a.earlyStopIterationCount == b.earlyStopIterationCount
                && a.scaleFeatures == b.scaleFeatures && a._optimizationStrategy == b._optimizationStrategy
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(l2Penalty); hasher.combine(l1Penalty); hasher.combine(maximumIterations); hasher.combine(stepSize)
            hasher.combine(convergenceThreshold); hasher.combine(earlyStopIterationCount); hasher.combine(scaleFeatures)
            hasher.combine(_optimizationStrategy)
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(l2Penalty, forKey: .l2Penalty)
            try c.encode(l1Penalty, forKey: .l1Penalty)
            try c.encode(maximumIterations, forKey: .maximumIterations)
            try c.encode(stepSize, forKey: .stepSize)
            try c.encode(convergenceThreshold, forKey: .convergenceThreshold)
            try c.encode(earlyStopIterationCount, forKey: .earlyStopIterationCount)
            try c.encode(scaleFeatures, forKey: .scaleFeatures)
            try c.encode(_optimizationStrategy, forKey: ._optimizationStrategy)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            l2Penalty = try c.decode(Double.self, forKey: .l2Penalty)
            l1Penalty = try c.decode(Double.self, forKey: .l1Penalty)
            maximumIterations = try c.decode(Int.self, forKey: .maximumIterations)
            stepSize = try c.decode(Double.self, forKey: .stepSize)
            convergenceThreshold = try c.decode(Double.self, forKey: .convergenceThreshold)
            earlyStopIterationCount = try c.decode(Int.self, forKey: .earlyStopIterationCount)
            scaleFeatures = try c.decode(Bool.self, forKey: .scaleFeatures)
            _optimizationStrategy = try c.decodeIfPresent(OptimizationStrategy.self, forKey: ._optimizationStrategy) ?? .automatic
        }
    }
}

// MARK: - LogisticRegressionClassifierModel

public struct LogisticRegressionClassifierModel<Scalar, Label>: Classifier
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Input = MLShapedArray<Scalar>
    public typealias Output = ClassificationDistribution<Label>

    internal var _coeficientes: [Scalar]
    internal var _rotulos: [Label]

    public var featureCount: Int {
        guard _rotulos.count > 1, !_coeficientes.isEmpty else { return -1 }
        return _coeficientes.count / (_rotulos.count - 1) - 1
    }

    public var coefficients: [Scalar] { _coeficientes }

    public init(coefficients: some Sequence<Scalar>, labels: Set<Label>) {
        _coeficientes = Array(coefficients)
        _rotulos = labels.sorted()
    }

    public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> ClassificationDistribution<Label> {
        guard input.scalarCount == featureCount else {
            throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "Expected input to have shape [\(Swift.max(0, featureCount))] but got \(input.shape).")
        }
        let pr = _cmlcSoftmax(_cmlcLogits(_coeficientes.map { Double($0) }, input.scalars.map { Double($0) }, _rotulos.count))
        return ClassificationDistribution(zip(_rotulos, pr).map { Classification(label: $0.0, probability: Float($0.1)) })
    }
}

extension LogisticRegressionClassifierModel: Sendable where Scalar: Sendable, Label: Sendable {}

internal struct _CMLCLogistica<Label: Codable>: Codable {
    var coefficients: [Double]
    var labels: [Label]
}

// MARK: - LogisticRegressionClassifier

public struct LogisticRegressionClassifier<Scalar, Label>: SupervisedEstimator
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Transformer = LogisticRegressionClassifierModel<Scalar, Label>
    public typealias Annotation = Label

    public var configuration: LogisticRegressionClassifier<Scalar, Label>.Configuration
    public var labels: Set<Label>

    public init(labels: Set<Label>, configuration: LogisticRegressionClassifier<Scalar, Label>.Configuration = Configuration()) {
        self.labels = labels
        self.configuration = configuration
    }

    internal var _penalidades: _CMLCPenalidades {
        _CMLCPenalidades(l1: configuration.l1Penalty, l2: configuration.l2Penalty, iteracoes: configuration.maximumIterations,
                         passo: configuration.stepSize, limiar: configuration.convergenceThreshold,
                         paradaAntecipada: configuration.earlyStopIterationCount, escala: configuration.scaleFeatures)
    }

    internal func _indices(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, Label>], _ ordem: [Label]) throws -> [Int] {
        var pos: [Label: Int] = [:]
        for (i, l) in ordem.enumerated() { pos[l] = i }
        return try itens.map {
            guard let i = pos[$0.annotation] else {
                throw PipelineDataError.unrecognizedCategory(operation: "fitted", category: "\($0.annotation)")
            }
            return i
        }
    }

    internal func _ajustar(_ treino: [AnnotatedFeature<MLShapedArray<Scalar>, Label>], _ val: [AnnotatedFeature<MLShapedArray<Scalar>, Label>]?,
                           inicio: LogisticRegressionClassifierModel<Scalar, Label>?, _ h: EventHandler?) throws -> LogisticRegressionClassifierModel<Scalar, Label> {
        let ordem = labels.sorted()
        guard ordem.count > 1 else {
            throw PipelineDataError.incompatibleConfiguration(operation: "fitted", debugDescription: "At least two labels are required.")
        }
        let (x, d) = try _cmlcLinhas(treino, "fitted")
        let y = try _indices(treino, ordem)
        var v: ([[Double]], [Int])?
        if let val, !val.isEmpty {
            let (xv, dv) = try _cmlcLinhas(val, "fitted")
            guard dv == d else {
                throw PipelineDataError.incompatibleShape(val[0].feature.shape, debugDescription: "Expected input to have shape \(treino[0].feature.shape) but got \(val[0].feature.shape).")
            }
            v = (xv, try _indices(val, ordem))
        }
        let ini = inicio.flatMap { $0.featureCount == d && $0._rotulos == ordem ? $0._coeficientes.map { Double($0) } : nil }
        let c = try _cmlcAjustarLogistica(x, y, d, ordem.count, _penalidades, inicio: ini, validacao: v,
                                          origem: "LogisticRegressionClassifier", h)
        return LogisticRegressionClassifierModel(coefficients: c.map { Scalar($0) }, labels: labels)
    }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> LogisticRegressionClassifier<Scalar, Label>.Transformer
        where Input: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label> {
        try _ajustar(Array(input), nil, inicio: nil, eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> LogisticRegressionClassifierModel<Scalar, Label>
        where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label>,
        Validation.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label> {
        try _ajustar(Array(input), Array(validation), inicio: nil, eventHandler)
    }

    public func encode(_ transformer: LogisticRegressionClassifierModel<Scalar, Label>, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(_CMLCLogistica(coefficients: transformer._coeficientes.map { Double($0) }, labels: transformer._rotulos))
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> LogisticRegressionClassifierModel<Scalar, Label> {
        let d = try decoder.decode(_CMLCLogistica<Label>.self)
        return LogisticRegressionClassifierModel(coefficients: d.coefficients.map { Scalar($0) }, labels: Set(d.labels))
    }
}

extension LogisticRegressionClassifier: UpdatableSupervisedEstimator {
    public func makeTransformer() -> LogisticRegressionClassifier<Scalar, Label>.Transformer {
        LogisticRegressionClassifierModel(coefficients: [Scalar](), labels: labels)
    }

    public func update<InputSequence>(_ transformer: inout LogisticRegressionClassifier<Scalar, Label>.Transformer, with input: InputSequence, eventHandler: EventHandler?) async throws
        where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label> {
        transformer = try _ajustar(Array(input), nil, inicio: transformer, eventHandler)
    }

    public func encodeWithOptimizer(_ transformer: LogisticRegressionClassifier<Scalar, Label>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encode(transformer, to: &encoder)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterations))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> LogisticRegressionClassifier<Scalar, Label>.Transformer {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension LogisticRegressionClassifier: Sendable where Scalar: Sendable, Label: Sendable {}

extension LogisticRegressionClassifier {
    public struct Configuration: Hashable, Codable, Sendable {
        public var l2Penalty: Double = 0.01
        public var l1Penalty: Double = 0
        public var maximumIterations: Int = 25
        public var stepSize: Double = 1
        public var convergenceThreshold: Double = 0.01
        public var earlyStopIterationCount: Int = 10
        public var scaleFeatures: Bool = true
        internal var _optimizationStrategy: OptimizationStrategy = .automatic

        public var optimizationStrategy: OptimizationStrategy {
            get { _optimizationStrategy }
            set { _optimizationStrategy = newValue }
        }

        public init() {}

        private enum CodingKeys: String, CodingKey {
            case l2Penalty, l1Penalty, maximumIterations, stepSize, convergenceThreshold, earlyStopIterationCount, scaleFeatures, _optimizationStrategy
        }

        public static func == (a: LogisticRegressionClassifier<Scalar, Label>.Configuration, b: LogisticRegressionClassifier<Scalar, Label>.Configuration) -> Bool {
            a.l2Penalty == b.l2Penalty && a.l1Penalty == b.l1Penalty && a.maximumIterations == b.maximumIterations && a.stepSize == b.stepSize
                && a.convergenceThreshold == b.convergenceThreshold && a.earlyStopIterationCount == b.earlyStopIterationCount
                && a.scaleFeatures == b.scaleFeatures && a._optimizationStrategy == b._optimizationStrategy
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(l2Penalty); hasher.combine(l1Penalty); hasher.combine(maximumIterations); hasher.combine(stepSize)
            hasher.combine(convergenceThreshold); hasher.combine(earlyStopIterationCount); hasher.combine(scaleFeatures)
            hasher.combine(_optimizationStrategy)
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(l2Penalty, forKey: .l2Penalty)
            try c.encode(l1Penalty, forKey: .l1Penalty)
            try c.encode(maximumIterations, forKey: .maximumIterations)
            try c.encode(stepSize, forKey: .stepSize)
            try c.encode(convergenceThreshold, forKey: .convergenceThreshold)
            try c.encode(earlyStopIterationCount, forKey: .earlyStopIterationCount)
            try c.encode(scaleFeatures, forKey: .scaleFeatures)
            try c.encode(_optimizationStrategy, forKey: ._optimizationStrategy)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            l2Penalty = try c.decode(Double.self, forKey: .l2Penalty)
            l1Penalty = try c.decode(Double.self, forKey: .l1Penalty)
            maximumIterations = try c.decode(Int.self, forKey: .maximumIterations)
            stepSize = try c.decode(Double.self, forKey: .stepSize)
            convergenceThreshold = try c.decode(Double.self, forKey: .convergenceThreshold)
            earlyStopIterationCount = try c.decode(Int.self, forKey: .earlyStopIterationCount)
            scaleFeatures = try c.decode(Bool.self, forKey: .scaleFeatures)
            _optimizationStrategy = try c.decodeIfPresent(OptimizationStrategy.self, forKey: ._optimizationStrategy) ?? .automatic
        }
    }
}

// MARK: - SlidingWindows

/// janelas de `length` linhas de uma matriz [linhas, colunas], andando `stride` linhas
public struct SlidingWindows<Scalar>: RandomAccessCollection, @unchecked Sendable where Scalar: MLShapedArrayScalar {
    public let input: MLShapedArray<Scalar>
    public let length: Int
    public let stride: Int

    public typealias Element = MLShapedArray<Scalar>
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<SlidingWindows<Scalar>>
    public typealias SubSequence = Slice<SlidingWindows<Scalar>>

    public var startIndex: Int { 0 }
    public var endIndex: Int {
        let linhas = input.shape.first ?? 0
        return linhas < length ? 0 : (linhas - length) / stride + 1
    }

    public init(input: MLShapedArray<Scalar>, length: Int, stride: Int = 1) throws {
        guard input.shape.count == 2 else {
            throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "The features shaped array must have two dimensions.")
        }
        guard length > 0, stride > 0 else {
            throw PipelineDataError.incompatibleConfiguration(operation: "TimeSeriesForecasterAnnotatedWindows", debugDescription: "The length and stride must be positive.")
        }
        self.input = input
        self.length = length
        self.stride = stride
    }

    public func index(before i: Int) -> Int { i - 1 }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(_ i: Int, offsetBy distance: Int) -> Int { i + distance }

    public subscript(position: Int) -> MLShapedArray<Scalar> {
        let colunas = input.shape[1]
        let todos = input.scalars
        let ini = position * stride * colunas
        return MLShapedArray(scalars: todos[ini..<(ini + length * colunas)], shape: [length, colunas])
    }

    public subscript(bounds: Range<Int>) -> Slice<SlidingWindows<Scalar>> { Slice(base: self, bounds: bounds) }
}

// MARK: - AnnotatedBatch

public struct AnnotatedBatch<Scalar> where Scalar: MLShapedArrayScalar {
    public var features: MLShapedArray<Scalar>
    public var annotations: MLShapedArray<Scalar>

    /// número de exemplos (a primeira dimensão)
    public var count: Int { features.shape.first ?? 0 }

    public init(features: MLShapedArray<Scalar>, annotations: MLShapedArray<Scalar>) {
        self.features = features
        self.annotations = annotations
    }
}

extension AnnotatedBatch {
    fileprivate enum _Chaves: String, CodingKey { case features, annotations }
}

extension AnnotatedBatch: Encodable where Scalar: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(features, forKey: .features)
        try c.encode(annotations, forKey: .annotations)
    }
}

extension AnnotatedBatch: Decodable where Scalar: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        features = try c.decode(MLShapedArray<Scalar>.self, forKey: .features)
        annotations = try c.decode(MLShapedArray<Scalar>.self, forKey: .annotations)
    }
}

extension AnnotatedBatch: Equatable where Scalar: Equatable {
    public static func == (a: AnnotatedBatch<Scalar>, b: AnnotatedBatch<Scalar>) -> Bool {
        a.features == b.features && a.annotations == b.annotations
    }
}

extension AnnotatedBatch: Sendable where Scalar: Sendable {}

// MARK: - Reshaper

public struct Reshaper<Scalar>: Transformer, Equatable, Codable where Scalar: MLShapedArrayScalar, Scalar: Decodable, Scalar: Encodable {
    public typealias Input = MLShapedArray<Scalar>
    public typealias Output = MLShapedArray<Scalar>

    public var shape: [Int]

    public init(shape: [Int]) {
        self.shape = shape
    }

    public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) throws -> MLShapedArray<Scalar> {
        let n = shape.reduce(1, *)
        guard n == input.scalarCount else {
            throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "Can't reshape to \(shape) because the number of elements is different (\(n) vs. \(input.scalarCount)).")
        }
        return MLShapedArray(scalars: input.scalars, shape: shape)
    }

    public func applied<S>(_ input: S, eventHandler: EventHandler? = nil) throws -> [MLShapedArray<Scalar>] where S: Sequence, S.Element == MLShapedArray<Scalar> {
        try input.map { try applied(to: $0, eventHandler: eventHandler) }
    }

    public static func == (a: Reshaper<Scalar>, b: Reshaper<Scalar>) -> Bool { a.shape == b.shape }

    private enum CodingKeys: String, CodingKey { case size, shape }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(shape.reduce(1, *), forKey: .size)
        try c.encode(shape, forKey: .shape)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        shape = try c.decode([Int].self, forKey: .shape)
    }
}

extension Reshaper: CustomDebugStringConvertible {
    public var debugDescription: String { "Reshape<shape: \(shape)>" }
}

extension Reshaper: Sendable where Scalar: Sendable {}

// MARK: - ColumnConcatenator

/// junta as colunas numéricas escolhidas numa coluna de MLShapedArray (uma linha por exemplo); as outras ficam
public struct ColumnConcatenator<Scalar>: TabularTransformer where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Input = DataFrame
    public typealias Output = DataFrame

    public var columnSelection: ColumnSelection
    public var concatenatedColumnName: String

    public init(columnSelection: ColumnSelection = .all, concatenatedColumnName: String = "features") {
        self.columnSelection = columnSelection
        self.concatenatedColumnName = concatenatedColumnName
    }

    public func applied(to input: DataFrame, eventHandler: EventHandler? = nil) throws -> DataFrame {
        let escolhidas = input.selecting(columnSelection).columns.filter { _cmlcNumerico($0.wrappedElementType) }.map(\.name)
        var valores = [[Scalar]](repeating: [], count: input.rows.count)
        for nome in escolhidas {
            let col = input[nome]
            for i in 0..<col.count {
                guard let v = col[i], let d = _cmlcComoDouble(v) else {
                    throw TabularPipelineDataError.missingValues(operation: "ColumnConcatenator", columnName: nome)
                }
                valores[i].append(Scalar(d))
            }
        }
        var saida = input
        for nome in escolhidas { saida.removeColumn(nome) }
        saida.append(column: Column<MLShapedArray<Scalar>>(name: concatenatedColumnName,
                                                           contents: valores.map { MLShapedArray(scalars: $0, shape: [$0.count]) }))
        return saida
    }
}

internal func _cmlcComoDouble(_ v: Any) -> Double? {
    switch v {
    case let x as Double: return x
    case let x as Float: return Double(x)
    case let x as Int: return Double(x)
    case let x as Int8: return Double(x)
    case let x as Int16: return Double(x)
    case let x as Int32: return Double(x)
    case let x as Int64: return Double(x)
    case let x as UInt: return Double(x)
    case let x as UInt8: return Double(x)
    case let x as UInt16: return Double(x)
    case let x as UInt32: return Double(x)
    case let x as UInt64: return Double(x)
    default: return nil
    }
}

extension ColumnConcatenator: CustomDebugStringConvertible {
    public var debugDescription: String {
        "ColumnConcatenator<columnSelection: \(columnSelection), concatenatedColumnName: \(concatenatedColumnName)>"
    }
}

extension ColumnConcatenator: Sendable where Scalar: Sendable {}

// MARK: - ModelCompatibilityError

public enum ModelCompatibilityError: LocalizedError, Equatable, Sendable {
    case missingLabel
    case missingLabelProbabilities
    case missingPredictedFeature
    case incompatibleLabelType
    case incompatibleInputDataFormat(expected: MLFeatureType, actual: MLFeatureType)
    case incompatibleInputMultiArrayDataType(MLMultiArrayDataType)
    case incompatibleOutputDataFormat(expected: MLFeatureType, actual: MLFeatureType)
    case incompatibleInputCount(expected: Int, actual: Int)
    case incompatibleOutputCount(expected: Int, actual: Int)
    case missingInput(name: String)
    case missingOutput(name: String)
    case incompatibleMetadataKey(name: String)

    public var errorDescription: String? { debugDescription }

    public static func == (a: ModelCompatibilityError, b: ModelCompatibilityError) -> Bool {
        switch (a, b) {
        case (.missingLabel, .missingLabel), (.missingLabelProbabilities, .missingLabelProbabilities),
             (.missingPredictedFeature, .missingPredictedFeature), (.incompatibleLabelType, .incompatibleLabelType):
            return true
        case let (.incompatibleInputDataFormat(e1, a1), .incompatibleInputDataFormat(e2, a2)): return e1 == e2 && a1 == a2
        case let (.incompatibleInputMultiArrayDataType(t1), .incompatibleInputMultiArrayDataType(t2)): return t1 == t2
        case let (.incompatibleOutputDataFormat(e1, a1), .incompatibleOutputDataFormat(e2, a2)): return e1 == e2 && a1 == a2
        case let (.incompatibleInputCount(e1, a1), .incompatibleInputCount(e2, a2)): return e1 == e2 && a1 == a2
        case let (.incompatibleOutputCount(e1, a1), .incompatibleOutputCount(e2, a2)): return e1 == e2 && a1 == a2
        case let (.missingInput(n1), .missingInput(n2)), let (.missingOutput(n1), .missingOutput(n2)),
             let (.incompatibleMetadataKey(n1), .incompatibleMetadataKey(n2)):
            return n1 == n2
        default: return false
        }
    }
}

extension ModelCompatibilityError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .missingLabel: return "The model is missing the label output."
        case .missingLabelProbabilities: return "The model is missing the label probabilities output."
        case .missingPredictedFeature: return "The model is missing the predicted feature output."
        case .incompatibleLabelType: return "The model label type must be string or integer."
        case let .incompatibleInputDataFormat(e, a): return "The model input expected to be \(e) but is \(a)."
        case .incompatibleInputMultiArrayDataType(let t): return "The model input multiarray data type expected to be Double but is \(t)."
        case let .incompatibleOutputDataFormat(e, a): return "The model output expected to be \(e) but is \(a)."
        case let .incompatibleInputCount(e, a): return "The model input count expected to be \(e) but is \(a)."
        case let .incompatibleOutputCount(e, a): return "The model output count expected to be \(e) but is \(a)."
        case .missingInput(let n): return "The model is missing the input '\(n)'."
        case .missingOutput(let n): return "The model is missing the output '\(n)'."
        case .incompatibleMetadataKey(let n): return "The model metadata key '\(n)' must be a string."
        }
    }
}
