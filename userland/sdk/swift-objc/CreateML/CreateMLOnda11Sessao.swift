// mOS — overlay Swift do CreateML (onda 11): sessões de treino. MLPhase, MLProgress (com as chaves do userInfo do
// Progress, os mesmos valores do macOS), MLCheckpoint, MLTrainingSessionParameters, MLTrainingSession e MLJob (os
// publishers do Combine de fase, checkpoints e resultado). A sessão guarda o estado num diretório (session.json, os
// dados de treino no formato de diretório do MLDataTable e um arquivo por checkpoint), então
// restoreTrainingSession(sessionParameters:) e init(checkpoint:) continuam o trabalho em outro processo.
// O treino dos modelos tabulares do mOS é de uma passada (forma fechada, Newton ou árvores inteiras), não um passo
// por iteração: a sessão corta o número de iterações do algoritmo em sessionParameters.iterations, treina numa vez
// e grava um checkpoint no fim da fase de treino. O mOS não grava os checkpoints intermediários que o macOS grava.
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import Combine

// MARK: - MLPhase

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
public enum MLPhase: String, Codable, Sendable {
    case initialized
    case extractingFeatures
    case training
    case evaluating
    case inferencing
}

// MARK: - MLProgress

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
public struct MLProgress: Codable {
    public var elapsedTime: TimeInterval
    public var phase: MLPhase
    public var itemCount: Int
    public var totalItemCount: Int?
    public var metrics: [MLProgress.Metric: Any]

    public init(phase: MLPhase) {
        self.elapsedTime = 0
        self.phase = phase
        self.itemCount = 0
        self.totalItemCount = nil
        self.metrics = [:]
    }

    /// o estado de um Progress de MLJob; nil para um Progress que não veio de um treino do CreateML
    public init?(progress: Progress) {
        guard let s = _CMLProgressTable.state(of: progress) else { return nil }
        self = s
    }

    public enum Metric: String, Codable, Hashable, CaseIterable, Sendable {
        case loss
        case contentLoss
        case styleLoss
        case accuracy
        case validationLoss
        case validationAccuracy
        case stylizedImageURL
        case rootMeanSquaredError
        case maximumError
        case validationRootMeanSquaredError
        case validationMaximumError
    }

    // as chaves do userInfo do Progress, com os valores do macOS
    public static let elapsedTimeKey = ProgressUserInfoKey(rawValue: "elapsed_time")
    public static let phaseKey = ProgressUserInfoKey(rawValue: "phase")
    public static let itemCountKey = ProgressUserInfoKey(rawValue: "item_count")
    public static let totalItemCountKey = ProgressUserInfoKey(rawValue: "total_item_count")
    public static let lossKey = ProgressUserInfoKey(rawValue: "loss")
    public static let contentLossKey = ProgressUserInfoKey(rawValue: "content_loss")
    public static let styleLossKey = ProgressUserInfoKey(rawValue: "style_loss")
    public static let accuracyKey = ProgressUserInfoKey(rawValue: "accuracy")
    public static let validationLossKey = ProgressUserInfoKey(rawValue: "validation_loss")
    public static let validationAccuracyKey = ProgressUserInfoKey(rawValue: "validation_accuracy")
    public static let stylizedImageKey = ProgressUserInfoKey(rawValue: "stylized_image")
    public static let rootMeanSquaredErrorKey = ProgressUserInfoKey(rawValue: "rmse")
    public static let maximumErrorKey = ProgressUserInfoKey(rawValue: "error")
    public static let validationRootMeanSquaredErrorKey = ProgressUserInfoKey(rawValue: "validation_rmse")
    public static let validationMaximumErrorKey = ProgressUserInfoKey(rawValue: "validation_error")

    private enum CodingKeys: String, CodingKey {
        case elapsedTime, phase, metrics, itemCount, totalItemCount
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        elapsedTime = try c.decodeIfPresent(Double.self, forKey: .elapsedTime) ?? 0
        phase = try c.decode(MLPhase.self, forKey: .phase)
        itemCount = try c.decodeIfPresent(Int.self, forKey: .itemCount) ?? 0
        totalItemCount = try c.decodeIfPresent(Int.self, forKey: .totalItemCount)
        metrics = c.contains(.metrics) ? try _cmlDecodeMetrics(try c.nestedUnkeyedContainer(forKey: .metrics)) : [:]
    }

    /// como no macOS: o tempo, a fase e as métricas (lista chave, valor)
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(elapsedTime, forKey: .elapsedTime)
        try c.encode(phase, forKey: .phase)
        var m = c.nestedUnkeyedContainer(forKey: .metrics)
        try _cmlEncodeMetrics(metrics, &m)
    }
}

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
extension MLProgress: @unchecked Sendable {}

/// valores das métricas: números, texto ou URL (stylizedImageURL)
internal func _cmlEncodeMetrics(_ metrics: [MLProgress.Metric: Any], _ m: inout UnkeyedEncodingContainer) throws {
    for k in MLProgress.Metric.allCases {
        guard let v = metrics[k] else { continue }
        switch v {
        case let d as Double: try m.encode(k); try m.encode(d)
        case let f as Float: try m.encode(k); try m.encode(Double(f))
        case let i as Int: try m.encode(k); try m.encode(i)
        case let u as URL: try m.encode(k); try m.encode(u.absoluteString)
        case let s as String: try m.encode(k); try m.encode(s)
        default:
            throw EncodingError.invalidValue(v, EncodingError.Context(codingPath: m.codingPath,
                debugDescription: "The value of the metric \(k.rawValue) isn't a number, a string or a URL."))
        }
    }
}

internal func _cmlDecodeMetrics(_ c: UnkeyedDecodingContainer) throws -> [MLProgress.Metric: Any] {
    var c = c
    var out: [MLProgress.Metric: Any] = [:]
    while !c.isAtEnd {
        let k = try c.decode(MLProgress.Metric.self)
        if c.isAtEnd { break }
        if let d = try? c.decode(Double.self) {
            out[k] = d
        } else {
            let s = try c.decode(String.self)
            out[k] = k == .stylizedImageURL ? (URL(string: s) ?? URL(fileURLWithPath: s)) as Any : s as Any
        }
    }
    return out
}

/// trava simples (o Foundation do mOS não tem NSLock)
internal final class _CMLLock {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit {
        pthread_mutex_destroy(m)
        m.deallocate()
    }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

/// o estado dos Progress dos MLJob, para MLProgress(progress:) (o Progress do mOS não tem userInfo)
internal enum _CMLProgressTable {
    static let lock = _CMLLock()
    static var table: [ObjectIdentifier: MLProgress] = [:]

    static func state(of p: Progress) -> MLProgress? {
        lock.lock()
        defer { lock.unlock() }
        return table[ObjectIdentifier(p)]
    }

    static func set(_ p: Progress, _ s: MLProgress?) {
        lock.lock()
        table[ObjectIdentifier(p)] = s
        lock.unlock()
    }
}

// MARK: - MLCheckpoint

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
public struct MLCheckpoint: Codable {
    public var url: URL
    public var phase: MLPhase
    public var iteration: Int
    public var date: Date
    internal var _metrics: [MLProgress.Metric: Any]

    public var metrics: [MLProgress.Metric: Any] {
        get { _metrics }
        set { _metrics = newValue }
    }

    internal init(url: URL, phase: MLPhase, iteration: Int, date: Date, metrics: [MLProgress.Metric: Any]) {
        self.url = url
        self.phase = phase
        self.iteration = iteration
        self.date = date
        self._metrics = metrics
    }

    private enum CodingKeys: String, CodingKey {
        case url, phase, iteration, date, metrics
    }

    /// a URL fica relativa ao diretório da sessão quando o userInfo do codificador traz "sessionDirectory"
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let path = try c.decode(String.self, forKey: .url)
        if !path.hasPrefix("/"), let dir = decoder.userInfo[_cmlSessionDirectoryKey] as? URL {
            url = dir.appendingPathComponent(path)
        } else {
            url = URL(fileURLWithPath: path)
        }
        phase = try c.decode(MLPhase.self, forKey: .phase)
        iteration = try c.decode(Int.self, forKey: .iteration)
        date = Date(timeIntervalSince1970: try c.decode(Double.self, forKey: .date))
        _metrics = c.contains(.metrics) ? try _cmlDecodeMetrics(try c.nestedUnkeyedContainer(forKey: .metrics)) : [:]
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        if let dir = encoder.userInfo[_cmlSessionDirectoryKey] as? URL, url.path.hasPrefix(dir.path + "/") {
            try c.encode(String(url.path.dropFirst(dir.path.count + 1)), forKey: .url)
        } else {
            try c.encode(url.path, forKey: .url)
        }
        try c.encode(phase, forKey: .phase)
        try c.encode(iteration, forKey: .iteration)
        try c.encode(date.timeIntervalSince1970, forKey: .date)
        var m = c.nestedUnkeyedContainer(forKey: .metrics)
        try _cmlEncodeMetrics(_metrics, &m)
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, *)
extension MLCheckpoint: @unchecked Sendable {}

internal let _cmlSessionDirectoryKey = CodingUserInfoKey(rawValue: "sessionDirectory")!

// MARK: - parâmetros da sessão

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
public struct MLTrainingSessionParameters: Sendable {
    public let sessionDirectory: URL?
    public var reportInterval: Int
    public var checkpointInterval: Int
    public var iterations: Int

    public init(sessionDirectory: URL? = nil, reportInterval: Int = 5, checkpointInterval: Int = 10, iterations: Int = 1000) {
        self.sessionDirectory = sessionDirectory
        self.reportInterval = reportInterval
        self.checkpointInterval = checkpointInterval
        self.iterations = iterations
    }
}

/// os padrões dos modelos tabulares no macOS
internal let _cmlTabularSessionDefaults = MLTrainingSessionParameters(sessionDirectory: nil, reportInterval: 10,
                                                                      checkpointInterval: 50, iterations: 1000)

// MARK: - o motor de uma sessão

/// o que uma sessão sabe fazer com a tarefa: validar os dados (extração), treinar até um número de iterações e ler
/// as métricas do modelo treinado; `spec` é o JSON que reconstrói o motor (gravado em session.json)
internal final class _CMLEngine {
    let kind: String
    let natural: Int
    let spec: _CMLJSON
    let extract: () throws -> Void
    let train: (Int) throws -> Any
    let metrics: (Any) -> [MLProgress.Metric: Any]

    init(kind: String, natural: Int, spec: _CMLJSON, extract: @escaping () throws -> Void,
         train: @escaping (Int) throws -> Any, metrics: @escaping (Any) -> [MLProgress.Metric: Any]) {
        self.kind = kind
        self.natural = natural
        self.spec = spec
        self.extract = extract
        self.train = train
        self.metrics = metrics
    }
}

internal func _cmlMetricsJSON(_ m: [MLProgress.Metric: Any]) -> _CMLJSON {
    var o: [(String, _CMLJSON)] = []
    for k in MLProgress.Metric.allCases {
        switch m[k] {
        case let d as Double: o.append((k.rawValue, .double(d)))
        case let i as Int: o.append((k.rawValue, .int(i)))
        case let u as URL: o.append((k.rawValue, .string(u.absoluteString)))
        case let s as String: o.append((k.rawValue, .string(s)))
        default: break
        }
    }
    return .object(o)
}

internal func _cmlMetricsFromJSON(_ j: _CMLJSON?) -> [MLProgress.Metric: Any] {
    guard case .object(let o)? = j else { return [:] }
    var out: [MLProgress.Metric: Any] = [:]
    for (k, v) in o {
        guard let m = MLProgress.Metric(rawValue: k) else { continue }
        switch v {
        case .int(let i): out[m] = Double(i)
        case .double(let d): out[m] = d
        case .string(let s): out[m] = m == .stylizedImageURL ? (URL(string: s) ?? URL(fileURLWithPath: s)) as Any : s as Any
        default: break
        }
    }
    return out
}

// MARK: - MLTrainingSession

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
final public class MLTrainingSession<Task> {
    final public let parameters: MLTrainingSessionParameters
    internal let _engine: _CMLEngine
    internal let _directory: URL
    internal let _lock = _CMLLock()
    internal var _date: Date
    internal var _phase: MLPhase
    internal var _iteration: Int
    internal var _checkpoints: [MLCheckpoint]
    /// o modelo do último treino deste processo (evita treinar de novo na avaliação)
    internal var _model: Task?

    internal init(parameters: MLTrainingSessionParameters, engine: _CMLEngine, directory: URL, date: Date = Date(),
                  phase: MLPhase = .initialized, iteration: Int = 0, checkpoints: [MLCheckpoint] = []) {
        self.parameters = parameters
        self._engine = engine
        self._directory = directory
        self._date = date
        self._phase = phase
        self._iteration = iteration
        self._checkpoints = checkpoints
    }

    final public var date: Date { _lock.lock(); defer { _lock.unlock() }; return _date }
    final public var phase: MLPhase { _lock.lock(); defer { _lock.unlock() }; return _phase }
    final public var iteration: Int { _lock.lock(); defer { _lock.unlock() }; return _iteration }
    final public var checkpoints: [MLCheckpoint] { _lock.lock(); defer { _lock.unlock() }; return _checkpoints }

    /// apaga do disco e da sessão os checkpoints que o predicado escolhe
    final public func removeCheckpoints(_ predicate: (MLCheckpoint) -> Bool) throws {
        _lock.lock()
        let all = _checkpoints
        _lock.unlock()
        var keep: [MLCheckpoint] = []
        for c in all {
            if predicate(c) {
                if FileManager.default.fileExists(atPath: c.url.path) {
                    do { try FileManager.default.removeItem(at: c.url) } catch {
                        throw MLCreateError.io(reason: "Can't remove the checkpoint \(c.url.path): \(error)")
                    }
                }
            } else {
                keep.append(c)
            }
        }
        _lock.lock()
        _checkpoints = keep
        _lock.unlock()
        try _save()
    }

    /// aproveita a extração já feita por outra sessão da mesma tarefa sobre os mesmos dados
    final public func reuseExtractedFeatures(from session: MLTrainingSession<Task>) throws {
        guard session._engine.kind == _engine.kind, session._engine.spec.serialized() == _engine.spec.serialized() else {
            throw MLCreateError.generic(reason: "The sessions don't train the same task on the same data.")
        }
        guard session.phase != .initialized && session.phase != .extractingFeatures else {
            throw MLCreateError.generic(reason: "The other session hasn't extracted the features yet.")
        }
        _lock.lock()
        if _phase == .initialized || _phase == .extractingFeatures { _phase = .training }
        _lock.unlock()
        try _save()
    }

    internal func _set(phase: MLPhase? = nil, iteration: Int? = nil, checkpoint: MLCheckpoint? = nil) {
        _lock.lock()
        if let p = phase { _phase = p }
        if let i = iteration { _iteration = i }
        if let c = checkpoint { _checkpoints.append(c) }
        _lock.unlock()
    }

    /// grava session.json (o estado e o spec do motor)
    internal func _save() throws {
        _lock.lock()
        let cks: [_CMLJSON] = _checkpoints.map {
            .object([("file", .string($0.url.lastPathComponent)), ("phase", .string($0.phase.rawValue)),
                     ("iteration", .int($0.iteration)), ("date", .double($0.date.timeIntervalSince1970)),
                     ("metrics", _cmlMetricsJSON($0._metrics))])
        }
        let doc = _CMLJSON.object([
            ("format", .int(1)), ("kind", .string(_engine.kind)), ("date", .double(_date.timeIntervalSince1970)),
            ("phase", .string(_phase.rawValue)), ("iteration", .int(_iteration)), ("checkpoints", .array(cks)),
            ("spec", _engine.spec),
        ])
        _lock.unlock()
        let f = _directory.appendingPathComponent("session.json")
        guard FileManager.default.createFile(atPath: f.path, contents: Data(doc.serialized().utf8), attributes: nil) else {
            throw MLCreateError.io(reason: "Can't write the session to \(_directory.path).")
        }
    }
}

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
extension MLTrainingSession: @unchecked Sendable {}

/// o diretório da sessão: o pedido, ou um novo no diretório temporário
internal func _cmlSessionDirectory(_ p: MLTrainingSessionParameters) throws -> URL {
    let dir = p.sessionDirectory
        ?? URL(fileURLWithPath: NSTemporaryDirectory() as String).appendingPathComponent("CreateML-session-\(UUID().uuidString)")
    do {
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true, attributes: nil)
    } catch {
        throw MLCreateError.io(reason: "Can't create the session directory \(dir.path): \(error)")
    }
    return dir
}

/// o que session.json guarda
internal struct _CMLSessionFile {
    var kind: String
    var date: Date
    var phase: MLPhase
    var iteration: Int
    var checkpoints: [MLCheckpoint]
    var spec: _CMLJSON
}

internal func _cmlReadSession(_ dir: URL) throws -> _CMLSessionFile {
    let f = dir.appendingPathComponent("session.json")
    guard let data = FileManager.default.contents(atPath: f.path), let o = _CMLJSON.parse(String(decoding: data, as: UTF8.self)),
          let kind = o["kind"]?.stringValue, let spec = o["spec"] else {
        throw MLCreateError.io(reason: "There's no training session in \(dir.path).")
    }
    var cks: [MLCheckpoint] = []
    for c in o["checkpoints"]?.arrayValue ?? [] {
        guard let file = c["file"]?.stringValue else { continue }
        cks.append(MLCheckpoint(url: dir.appendingPathComponent(file),
                                phase: MLPhase(rawValue: c["phase"]?.stringValue ?? "") ?? .training,
                                iteration: c["iteration"]?.intValue ?? 0,
                                date: Date(timeIntervalSince1970: c["date"]?.doubleValue ?? 0),
                                metrics: _cmlMetricsFromJSON(c["metrics"])))
    }
    return _CMLSessionFile(kind: kind, date: Date(timeIntervalSince1970: o["date"]?.doubleValue ?? 0),
                           phase: MLPhase(rawValue: o["phase"]?.stringValue ?? "") ?? .initialized,
                           iteration: o["iteration"]?.intValue ?? 0, checkpoints: cks, spec: spec)
}

// MARK: - MLJob

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
final public class MLJob<Result>: Cancellable {
    final public let startDate: Date
    final public let progress: Progress
    internal let _lock = _CMLLock()
    internal var _canceled = false
    internal let _phase: CurrentValueSubject<MLPhase, Never>
    internal let _checkpointSubject = PassthroughSubject<MLCheckpoint, Never>()
    internal var _checkpointList: [MLCheckpoint] = []
    internal var _checkpointsDone = false
    internal let _result = CurrentValueSubject<Swift.Result<Result, any Error>?, Never>(nil)

    internal init(phase: MLPhase, total: Int) {
        startDate = Date()
        progress = Progress(totalUnitCount: Int64(Swift.max(total, 1)))
        _phase = CurrentValueSubject(phase)
        var s = MLProgress(phase: phase)
        s.totalItemCount = total
        _CMLProgressTable.set(progress, s)
    }

    final public var isCanceled: Bool {
        _lock.lock()
        defer { _lock.unlock() }
        return _canceled
    }

    /// os checkpoints já gravados por este trabalho e os que vierem
    final public var checkpoints: AnyPublisher<MLCheckpoint, Never> {
        Deferred { () -> AnyPublisher<MLCheckpoint, Never> in
            self._lock.lock()
            let past = self._checkpointList
            let done = self._checkpointsDone
            self._lock.unlock()
            if done { return past.publisher.eraseToAnyPublisher() }
            return past.publisher.append(self._checkpointSubject).eraseToAnyPublisher()
        }.eraseToAnyPublisher()
    }

    /// o modelo treinado, ou o erro do treino
    final public var result: AnyPublisher<Result, any Error> {
        _result.compactMap { $0 }.first().tryMap { try $0.get() }.eraseToAnyPublisher()
    }

    final public var phase: AnyPublisher<MLPhase, Never> {
        _phase.eraseToAnyPublisher()
    }

    /// o treino para no próximo passo e o resultado sai com CancellationError
    final public func cancel() {
        _lock.lock()
        _canceled = true
        _lock.unlock()
        progress.cancel()
    }

    deinit {
        _CMLProgressTable.set(progress, nil)
    }

    internal func _report(phase: MLPhase, item: Int, total: Int, metrics: [MLProgress.Metric: Any]) {
        var s = MLProgress(phase: phase)
        s.elapsedTime = Date().timeIntervalSince(startDate)
        s.itemCount = item
        s.totalItemCount = total
        s.metrics = metrics
        _CMLProgressTable.set(progress, s)
        progress.completedUnitCount = Int64(item)
        if _phase.value != phase { _phase.send(phase) }
    }

    internal func _emit(_ c: MLCheckpoint) {
        _lock.lock()
        _checkpointList.append(c)
        _lock.unlock()
        _checkpointSubject.send(c)
    }

    internal func _finish(_ r: Swift.Result<Result, any Error>) {
        _lock.lock()
        _checkpointsDone = true
        _lock.unlock()
        _checkpointSubject.send(completion: .finished)
        _result.send(r)
        _phase.send(completion: .finished)
    }
}

@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
extension MLJob: @unchecked Sendable {}

/// roda a sessão numa fila de fundo: extração (validação dos dados), treino até as iterações pedidas, checkpoint,
/// avaliação; o resultado é o modelo
@available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
internal func _cmlRun<T>(_ session: MLTrainingSession<T>) -> MLJob<T> {
    let e = session._engine
    let total = Swift.max(1, Swift.min(session.parameters.iterations, e.natural))
    let job = MLJob<T>(phase: session.phase, total: total)
    DispatchQueue.global().async {
        func checkCancel() throws {
            if job.isCanceled { throw CancellationError() }
        }
        do {
            var model: T? = session._model
            if session.phase == .initialized || session.phase == .extractingFeatures {
                session._set(phase: .extractingFeatures)
                job._report(phase: .extractingFeatures, item: 0, total: total, metrics: [:])
                try e.extract()
                try checkCancel()
                session._set(phase: .training)
                try session._save()
            }
            if session.phase == .training {
                job._report(phase: .training, item: session.iteration, total: total, metrics: [:])
                if session.iteration < total || model == nil {
                    guard let m = try e.train(total) as? T else {
                        throw MLCreateError.type(reason: "The session's task doesn't match \(T.self).")
                    }
                    model = m
                    session._model = m
                }
                try checkCancel()
                let mt = e.metrics(model!)
                if session.iteration < total {
                    let url = session._directory.appendingPathComponent(String(format: "training-%09d.checkpoint", total))
                    let ck = MLCheckpoint(url: url, phase: .training, iteration: total, date: Date(), metrics: mt)
                    let enc = JSONEncoder()
                    enc.userInfo[_cmlSessionDirectoryKey] = session._directory
                    let data = try enc.encode(ck)
                    guard FileManager.default.createFile(atPath: url.path, contents: data, attributes: nil) else {
                        throw MLCreateError.io(reason: "Can't write the checkpoint \(url.path).")
                    }
                    session._set(iteration: total, checkpoint: ck)
                    job._emit(ck)
                }
                job._report(phase: .training, item: total, total: total, metrics: mt)
                session._set(phase: .evaluating)
                try session._save()
            }
            if model == nil {
                guard let m = try e.train(Swift.max(1, session.iteration)) as? T else {
                    throw MLCreateError.type(reason: "The session's task doesn't match \(T.self).")
                }
                model = m
                session._model = m
            }
            try checkCancel()
            job._report(phase: .evaluating, item: total, total: total, metrics: e.metrics(model!))
            session._set(phase: .inferencing)
            try session._save()
            job._finish(.success(model!))
        } catch {
            job._finish(.failure(error))
        }
    }
    return job
}
