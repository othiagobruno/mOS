// mOS — overlay Swift do CreateMLComponents: árvores com gradient boosting na CPU (BoostedTreeRegressor,
// BoostedTreeClassifier, TreeRegressorModel, TreeClassifierModel e BoostedTreeConfiguration). O motor é de segunda
// ordem, como o XGBoost: gradiente e hessiana por linha, ganho com regularização L2 (lambda 1) e poda pela redução
// mínima de perda, subamostragem de linhas e colunas, árvores paralelas por iteração e parada antecipada na validação.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - configuração

public struct BoostedTreeConfiguration: Hashable, Codable, Sendable {
    internal var _passo: Double = 0.3
    public var learningRate: Double {
        get { _passo }
        set { _passo = newValue }
    }
    public var maximumDepth: Int = 6
    public var maximumIterations: Int = 10
    public var minimumLossReduction: Double = 0
    public var minimumChildWeight: Double = 0.1
    public var randomSeed: Int = 42
    public var stepSize: Double {
        get { _passo }
        set { _passo = newValue }
    }
    public var earlyStoppingIterationCount: Int?
    public var rowSubsample: Double = 1
    public var columnSubsample: Double = 1
    public var parallelTreeCount: Int = 1
    public init() {}
}

// MARK: - motor

internal struct _CMLCNo: Codable, Sendable {
    /// atributo do teste; negativo numa folha
    var atributo: Int
    var limiar: Double
    /// para onde vai o valor ausente (NaN)
    var ausenteEsquerda: Bool
    var esquerda: Int
    var direita: Int
    var valor: Double
}

internal struct _CMLCArvore: Codable, Sendable {
    var saida: Int
    var nos: [_CMLCNo]

    func avalia(_ x: [Double]) -> Double {
        var i = 0
        while nos[i].atributo >= 0 {
            let n = nos[i]
            let v = x[n.atributo]
            i = v.isNaN ? (n.ausenteEsquerda ? n.esquerda : n.direita) : (v < n.limiar ? n.esquerda : n.direita)
        }
        return nos[i].valor
    }
}

internal struct _CMLCConjunto: Codable, Sendable {
    var base: [Double]
    var arvores: [_CMLCArvore] = []

    func margens(_ x: [Double]) -> [Double] {
        var f = base
        for a in arvores { f[a.saida] += a.avalia(x) }
        return f
    }
}

internal let _cmlcLambda = 1.0

/// cresce uma árvore pelo ganho de segunda ordem; as folhas já saem multiplicadas por `escala`
internal func _cmlcCresce(_ x: [[Double]], _ g: [Double], _ h: [Double], linhas: [Int], atributos: [Int],
                          _ cfg: BoostedTreeConfiguration, escala: Double, saida: Int) -> _CMLCArvore {
    var nos: [_CMLCNo] = []
    func folha(_ G: Double, _ H: Double) -> Int {
        nos.append(_CMLCNo(atributo: -1, limiar: 0, ausenteEsquerda: true, esquerda: -1, direita: -1, valor: -G / (H + _cmlcLambda) * escala))
        return nos.count - 1
    }
    func pontua(_ G: Double, _ H: Double) -> Double { G * G / (H + _cmlcLambda) }
    func cresce(_ rs: [Int], _ prof: Int) -> Int {
        var G = 0.0, H = 0.0
        for r in rs { G += g[r]; H += h[r] }
        guard prof < cfg.maximumDepth, rs.count >= 2 else { return folha(G, H) }
        var melhor = (ganho: 0.0, atributo: -1, limiar: 0.0, ausenteEsq: true)
        for a in atributos {
            var presentes = rs.filter { !x[$0][a].isNaN }
            guard presentes.count >= 2 else { continue }
            presentes.sort { x[$0][a] < x[$1][a] }
            var GA = 0.0, HA = 0.0
            for r in rs where x[r][a].isNaN { GA += g[r]; HA += h[r] }
            var GL = 0.0, HL = 0.0
            for k in 0..<(presentes.count - 1) {
                let r = presentes[k]
                GL += g[r]; HL += h[r]
                let v = x[r][a], prox = x[presentes[k + 1]][a]
                guard v < prox else { continue }
                // o ausente vai para o lado de maior ganho
                for esq in [true, false] {
                    let gl = GL + (esq ? GA : 0), hl = HL + (esq ? HA : 0)
                    let gr = G - gl, hr = H - hl
                    guard hl >= cfg.minimumChildWeight, hr >= cfg.minimumChildWeight else { continue }
                    let ganho = 0.5 * (pontua(gl, hl) + pontua(gr, hr) - pontua(G, H)) - cfg.minimumLossReduction
                    if ganho > melhor.ganho { melhor = (ganho, a, (v + prox) / 2, esq) }
                }
            }
        }
        guard melhor.atributo >= 0 else { return folha(G, H) }
        let a = melhor.atributo
        let vaiEsq: (Int) -> Bool = { r in x[r][a].isNaN ? melhor.ausenteEsq : x[r][a] < melhor.limiar }
        nos.append(_CMLCNo(atributo: a, limiar: melhor.limiar, ausenteEsquerda: melhor.ausenteEsq, esquerda: -1, direita: -1, valor: 0))
        let eu = nos.count - 1
        let e = cresce(rs.filter(vaiEsq), prof + 1)
        let d = cresce(rs.filter { !vaiEsq($0) }, prof + 1)
        nos[eu].esquerda = e
        nos[eu].direita = d
        return eu
    }
    _ = cresce(linhas, 0)
    return _CMLCArvore(saida: saida, nos: nos)
}

internal func _cmlcSorteia(_ n: Int, _ fracao: Double, _ g: inout _CMLCAleatorio) -> [Int] {
    guard fracao < 1 else { return Array(0..<n) }
    let k = Swift.max(1, Int((Double(n) * fracao).rounded()))
    var idx = Array(0..<n)
    idx.shuffle(using: &g)
    return Array(idx.prefix(k)).sorted()
}

internal func _cmlcSoftmax(_ z: [Double]) -> [Double] {
    let m = z.max() ?? 0
    let e = z.map { Foundation.exp($0 - m) }
    let s = e.reduce(0, +)
    return e.map { $0 / s }
}

/// perda por linha: quadrática na regressão, entropia cruzada na classificação
internal enum _CMLCPerda {
    case quadratica([Double])
    case entropia([Int], Int)

    var saidas: Int {
        if case .entropia(_, let k) = self { return k }
        return 1
    }

    func gradientes(_ f: [[Double]], saida k: Int) -> ([Double], [Double]) {
        switch self {
        case .quadratica(let y):
            return (zip(f, y).map { $0[0] - $1 }, [Double](repeating: 1, count: y.count))
        case .entropia(let y, _):
            var g = [Double](), h = [Double]()
            g.reserveCapacity(y.count); h.reserveCapacity(y.count)
            for (fi, yi) in zip(f, y) {
                let p = _cmlcSoftmax(fi)[k]
                g.append(p - (yi == k ? 1 : 0))
                h.append(Swift.max(p * (1 - p), 1e-6))
            }
            return (g, h)
        }
    }

    func perda(_ f: [[Double]]) -> Double {
        guard !f.isEmpty else { return 0 }
        switch self {
        case .quadratica(let y):
            return (zip(f, y).map { ($0[0] - $1) * ($0[0] - $1) }.reduce(0, +) / Double(y.count)).squareRoot()
        case .entropia(let y, _):
            return zip(f, y).map { -Foundation.log(Swift.max(_cmlcSoftmax($0)[$1], 1e-15)) }.reduce(0, +) / Double(y.count)
        }
    }

    func acerto(_ f: [[Double]]) -> Double {
        guard case .entropia(let y, _) = self, !f.isEmpty else { return 0 }
        var ok = 0
        for (fi, yi) in zip(f, y) where fi.indices.max(by: { fi[$0] < fi[$1] }) == yi { ok += 1 }
        return Double(ok) / Double(y.count)
    }
}

/// soma `maximumIterations` etapas ao conjunto; com validação e parada antecipada fica o melhor prefixo
internal func _cmlcImpulsiona(_ conj: inout _CMLCConjunto, _ x: [[Double]], _ perda: _CMLCPerda,
                              validacao: ([[Double]], _CMLCPerda)?, _ cfg: BoostedTreeConfiguration,
                              origem: Any, _ h: EventHandler?) throws {
    guard !x.isEmpty else { throw PipelineDataError.emptyInput(operation: "\(origem)") }
    var g = _CMLCAleatorio(semente: cfg.randomSeed &+ conj.arvores.count)
    let nAtr = x[0].count
    var f = x.map { conj.margens($0) }
    var fv = validacao.map { v in v.0.map { conj.margens($0) } } ?? []
    var melhorPerda = Double.infinity
    var melhorTam = conj.arvores.count
    var semMelhora = 0
    let paralelas = Swift.max(1, cfg.parallelTreeCount)
    for it in 0..<Swift.max(0, cfg.maximumIterations) {
        try Task.checkCancellation()
        var novas: [_CMLCArvore] = []
        for k in 0..<perda.saidas {
            let (gr, he) = perda.gradientes(f, saida: k)
            for _ in 0..<paralelas {
                let linhas = _cmlcSorteia(x.count, cfg.rowSubsample, &g)
                let atrs = _cmlcSorteia(nAtr, cfg.columnSubsample, &g)
                novas.append(_cmlcCresce(x, gr, he, linhas: linhas, atributos: atrs, cfg, escala: cfg.learningRate / Double(paralelas), saida: k))
            }
        }
        for a in novas {
            for i in x.indices { f[i][a.saida] += a.avalia(x[i]) }
            if let v = validacao { for i in v.0.indices { fv[i][a.saida] += a.avalia(v.0[i]) } }
        }
        conj.arvores += novas
        var m: [MetricsKey: any Sendable] = [:]
        let pt = perda.perda(f)
        if case .entropia = perda {
            m[.trainingLoss] = pt
            m[.trainingAccuracy] = perda.acerto(f)
        } else {
            m[.trainingError] = pt
        }
        if let v = validacao {
            let pv = v.1.perda(fv)
            if case .entropia = v.1 {
                m[.validationLoss] = pv
                m[.validationAccuracy] = v.1.acerto(fv)
            } else {
                m[.validationError] = pv
            }
            if pv < melhorPerda {
                melhorPerda = pv
                melhorTam = conj.arvores.count
                semMelhora = 0
            } else {
                semMelhora += 1
            }
        }
        _cmlcProgresso(origem, it + 1, cfg.maximumIterations, h, m)
        if let parar = cfg.earlyStoppingIterationCount, validacao != nil, semMelhora >= parar { break }
    }
    if cfg.earlyStoppingIterationCount != nil, validacao != nil, melhorTam < conj.arvores.count {
        conj.arvores.removeSubrange(melhorTam...)
    }
}

// MARK: - leitura do DataFrame

internal func _cmlcDuplo(_ v: Any?) -> Double? {
    switch v {
    case let d as Double: return d
    case let d as Float: return Double(d)
    case let d as Int: return Double(d)
    case let d as Int8: return Double(d)
    case let d as Int16: return Double(d)
    case let d as Int32: return Double(d)
    case let d as Int64: return Double(d)
    case let d as UInt: return Double(d)
    case let d as UInt8: return Double(d)
    case let d as UInt16: return Double(d)
    case let d as UInt32: return Double(d)
    case let d as UInt64: return Double(d)
    case let d as Bool: return d ? 1 : 0
    default: return nil
    }
}

internal func _cmlcTipoNumerico(_ t: any Any.Type) -> Bool { _cmlcNumerico(t) || t == Bool.self }

/// matriz linha a linha dos atributos numéricos (ausente vira NaN)
internal func _cmlcMatriz(_ df: DataFrame, _ nomes: [String], _ op: String) throws -> [[Double]] {
    var cols: [AnyColumn] = []
    for n in nomes {
        guard let i = df.indexOfColumn(n) else { throw TabularPipelineDataError.missingColumn(operation: op, columnName: n) }
        let c = df.columns[i]
        guard _cmlcTipoNumerico(c.wrappedElementType) else {
            throw TabularPipelineDataError.incorrectType(operation: op, columnName: n, actual: "\(c.wrappedElementType)", expected: "Double")
        }
        cols.append(c)
    }
    let linhas = df.shape.rows
    var x = [[Double]](repeating: [Double](repeating: .nan, count: nomes.count), count: linhas)
    for (j, c) in cols.enumerated() {
        for i in 0..<linhas { x[i][j] = _cmlcDuplo(c[i]) ?? .nan }
    }
    return x
}

// MARK: - modelos

internal struct _CMLCDadosArvores: Codable {
    var conjunto: _CMLCConjunto
    var atributos: [String]
    var predicao: String
}

public struct TreeRegressorModel: TabularTransformer, Sendable {
    internal var _conjunto: _CMLCConjunto
    internal var _atributos: [String]
    public var featureColumnNames: [String] { _atributos }
    public var predictionColumnName: String

    internal init(_ conjunto: _CMLCConjunto, atributos: [String], predicao: String) {
        _conjunto = conjunto
        _atributos = atributos
        predictionColumnName = predicao
    }

    public func applied(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        let x = try _cmlcMatriz(input, _atributos, "TreeRegressorModel")
        var df = input
        _cmlcPoeColuna(&df, predictionColumnName, x.map { _conjunto.margens($0)[0] })
        return df
    }

    public typealias Input = DataFrame
    public typealias Output = DataFrame
}

extension TreeRegressorModel: CustomDebugStringConvertible {
    public var debugDescription: String {
        "TreeRegressorModel(trees: \(_conjunto.arvores.count), features: \(_atributos), prediction: \(predictionColumnName))"
    }
}

public struct TreeClassifierModel<Label>: TabularTransformer, @unchecked Sendable where Label: Hashable {
    internal var _conjunto: _CMLCConjunto
    internal var _atributos: [String]
    internal var _rotulos: [Label]
    public var featureColumnNames: [String] { _atributos }
    public var predictionColumnName: String
    public var classCount: Int { _rotulos.count }

    internal init(_ conjunto: _CMLCConjunto, atributos: [String], rotulos: [Label], predicao: String) {
        _conjunto = conjunto
        _atributos = atributos
        _rotulos = rotulos
        predictionColumnName = predicao
    }

    internal func _distribuicao(_ x: [Double]) -> ClassificationDistribution<Label> {
        let p = _cmlcSoftmax(_conjunto.margens(x))
        return ClassificationDistribution(zip(_rotulos, p).map { Classification(label: $0, probability: Float($1)) })
    }

    public func applied(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        let x = try _cmlcMatriz(input, _atributos, "TreeClassifierModel")
        var df = input
        _cmlcPoeColuna(&df, predictionColumnName, x.map(_distribuicao))
        return df
    }

    /// uma coluna (`predictionColumnName`) com a distribuição de cada linha
    public func buildDataFrame(_ distributions: [ClassificationDistribution<Label>]) -> DataFrame {
        var df = DataFrame()
        df.append(column: Column(name: predictionColumnName, contents: distributions))
        return df
    }

    public typealias Input = DataFrame
    public typealias Output = DataFrame
}

extension TreeClassifierModel: CustomDebugStringConvertible {
    public var debugDescription: String {
        "TreeClassifierModel(classes: \(_rotulos.count), trees: \(_conjunto.arvores.count), features: \(_atributos), prediction: \(predictionColumnName))"
    }
}

// MARK: - estimadores

public struct BoostedTreeRegressor<Annotation>: SupervisedTabularEstimator {
    public typealias Transformer = TreeRegressorModel
    internal var _configuracao: BoostedTreeConfiguration
    public var configuration: BoostedTreeConfiguration {
        get { _configuracao }
        set { _configuracao = newValue }
    }
    public var annotationColumnID: ColumnID<Annotation>
    public var featureColumnNames: [String]

    public init(annotationColumnName: String, featureColumnNames: [String], configuration: BoostedTreeConfiguration = BoostedTreeConfiguration()) {
        annotationColumnID = ColumnID(annotationColumnName, Annotation.self)
        self.featureColumnNames = featureColumnNames
        _configuracao = configuration
    }

    /// linhas com alvo ausente ficam de fora
    internal func _dados(_ df: DataFrame) throws -> ([[Double]], [Double]) {
        let op = "BoostedTreeRegressor"
        guard let i = df.indexOfColumn(annotationColumnID.name) else {
            throw TabularPipelineDataError.missingColumn(operation: op, columnName: annotationColumnID.name)
        }
        let c = df.columns[i]
        guard _cmlcTipoNumerico(c.wrappedElementType) else {
            throw TabularPipelineDataError.incorrectType(operation: op, columnName: c.name, actual: "\(c.wrappedElementType)", expected: "Double")
        }
        let x = try _cmlcMatriz(df, featureColumnNames, op)
        var xs: [[Double]] = [], ys: [Double] = []
        for r in 0..<df.shape.rows {
            guard let y = _cmlcDuplo(c[r]), !y.isNaN else { continue }
            xs.append(x[r]); ys.append(y)
        }
        return (xs, ys)
    }

    public func fitted(to input: DataFrame, validateOn validation: DataFrame? = nil, eventHandler: EventHandler? = nil) async throws -> TreeRegressorModel {
        let (x, y) = try _dados(input)
        guard !y.isEmpty else { throw PipelineDataError.emptyInput(operation: "BoostedTreeRegressor") }
        var m = makeTransformer()
        m._conjunto.base = [y.reduce(0, +) / Double(y.count)]
        let v = try validation.map { try _dados($0) }
        try _cmlcImpulsiona(&m._conjunto, x, .quadratica(y), validacao: v.map { ($0.0, .quadratica($0.1)) }, configuration, origem: self, eventHandler)
        return m
    }

    public func encode(_ transformer: TreeRegressorModel, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(_CMLCDadosArvores(conjunto: transformer._conjunto, atributos: transformer._atributos, predicao: transformer.predictionColumnName))
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> TreeRegressorModel {
        let d = try decoder.decode(_CMLCDadosArvores.self)
        return TreeRegressorModel(d.conjunto, atributos: d.atributos, predicao: d.predicao)
    }
}

extension BoostedTreeRegressor: UpdatableSupervisedTabularEstimator {
    public func makeTransformer() -> TreeRegressorModel {
        TreeRegressorModel(_CMLCConjunto(base: [0]), atributos: featureColumnNames, predicao: annotationColumnID.name)
    }

    /// continua o boosting a partir das previsões do modelo atual
    public func update(_ transformer: inout TreeRegressorModel, with input: DataFrame, eventHandler: EventHandler?) async throws {
        let (x, y) = try _dados(input)
        try _cmlcImpulsiona(&transformer._conjunto, x, .quadratica(y), validacao: nil, configuration, origem: self, eventHandler)
    }

    public func encodeWithOptimizer(_ transformer: TreeRegressorModel, to encoder: inout any EstimatorEncoder) throws {
        try encode(transformer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> TreeRegressorModel {
        try decode(from: &decoder)
    }
}

extension BoostedTreeRegressor: Sendable where Annotation: Sendable {}

public struct BoostedTreeClassifier<Label>: SupervisedTabularEstimator where Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Transformer = TreeClassifierModel<Label>
    public typealias Annotation = Label
    internal var _configuracao: BoostedTreeConfiguration
    public var configuration: BoostedTreeConfiguration {
        get { _configuracao }
        set { _configuracao = newValue }
    }
    public var annotationColumnID: ColumnID<Label>
    public var featureColumnNames: [String]
    public var labels: Set<Label?>

    public init(labels: Set<Label?>, annotationColumnName: String, featureColumnNames: [String], configuration: BoostedTreeConfiguration = BoostedTreeConfiguration()) {
        self.labels = labels
        annotationColumnID = ColumnID(annotationColumnName, Label.self)
        self.featureColumnNames = featureColumnNames
        _configuracao = configuration
    }

    /// classes em ordem crescente; o rótulo ausente não é classe
    internal var _classes: [Label] { _cmlcOrdena(labels).compactMap { $0 } }

    public func encodeLabels(_ annotations: some Collection<Label?>) throws -> (labels: [String?], encoded: [Int]) {
        let ord = _cmlcOrdena(labels)
        var idx: [Label?: Int] = [:]
        for (i, l) in ord.enumerated() { idx[l] = i }
        let cod = try annotations.map { a -> Int in
            guard let i = idx[a] else { throw PipelineDataError.unrecognizedCategory(operation: "BoostedTreeClassifier", category: a.map { "\($0)" } ?? "nil") }
            return i
        }
        return (ord.map { $0.map { "\($0)" } }, cod)
    }

    internal func _dados(_ df: DataFrame) throws -> ([[Double]], [Int]) {
        let op = "BoostedTreeClassifier"
        let a = try _cmlcColuna(df, annotationColumnID.name, Label.self, op)
        let x = try _cmlcMatriz(df, featureColumnNames, op)
        let classes = _classes
        var idx: [Label: Int] = [:]
        for (i, l) in classes.enumerated() { idx[l] = i }
        var xs: [[Double]] = [], ys: [Int] = []
        for r in 0..<df.shape.rows {
            guard let l = a[r] else { continue }
            guard let k = idx[l] else { throw PipelineDataError.unrecognizedCategory(operation: op, category: "\(l)") }
            xs.append(x[r]); ys.append(k)
        }
        return (xs, ys)
    }

    public func fitted(to input: DataFrame, validateOn validation: DataFrame? = nil, eventHandler: EventHandler? = nil) async throws -> TreeClassifierModel<Label> {
        let k = _classes.count
        guard k >= 2 else {
            throw PipelineDataError.incompatibleConfiguration(operation: "BoostedTreeClassifier", debugDescription: "At least two labels are required.")
        }
        let (x, y) = try _dados(input)
        var m = makeTransformer()
        // margem inicial: log da frequência de cada classe
        var cont = [Double](repeating: 1, count: k)
        for c in y { cont[c] += 1 }
        let tot = cont.reduce(0, +)
        m._conjunto.base = cont.map { Foundation.log($0 / tot) }
        let v = try validation.map { try _dados($0) }
        try _cmlcImpulsiona(&m._conjunto, x, .entropia(y, k), validacao: v.map { ($0.0, .entropia($0.1, k)) }, configuration, origem: self, eventHandler)
        return m
    }

    internal struct _Dados: Codable {
        var arvores: _CMLCDadosArvores
        var rotulos: [Label]
    }

    public func encode(_ transformer: TreeClassifierModel<Label>, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(_Dados(arvores: _CMLCDadosArvores(conjunto: transformer._conjunto, atributos: transformer._atributos, predicao: transformer.predictionColumnName),
                                  rotulos: transformer._rotulos))
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> TreeClassifierModel<Label> {
        let d = try decoder.decode(_Dados.self)
        return TreeClassifierModel(d.arvores.conjunto, atributos: d.arvores.atributos, rotulos: d.rotulos, predicao: d.arvores.predicao)
    }
}

extension BoostedTreeClassifier: UpdatableSupervisedTabularEstimator {
    public func makeTransformer() -> TreeClassifierModel<Label> {
        let c = _classes
        return TreeClassifierModel(_CMLCConjunto(base: [Double](repeating: 0, count: c.count)), atributos: featureColumnNames, rotulos: c,
                                   predicao: annotationColumnID.name)
    }

    public func update(_ transformer: inout TreeClassifierModel<Label>, with input: DataFrame, eventHandler: EventHandler?) async throws {
        guard transformer._rotulos == _classes else {
            throw ModelUpdateError.invalidState(debugDescription: "The model labels don't match the estimator labels.")
        }
        let (x, y) = try _dados(input)
        try _cmlcImpulsiona(&transformer._conjunto, x, .entropia(y, _classes.count), validacao: nil, configuration, origem: self, eventHandler)
    }

    public func encodeWithOptimizer(_ transformer: TreeClassifierModel<Label>, to encoder: inout any EstimatorEncoder) throws {
        try encode(transformer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> TreeClassifierModel<Label> {
        try decode(from: &decoder)
    }
}

extension BoostedTreeClassifier: Sendable where Label: Sendable {}
