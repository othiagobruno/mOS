// mOS — MetricKit (Swift, macOS 27): MetricManager, os grupos e os resultados de métrica, as unidades próprias do
// MetricKit e os identificadores (domínios de estado, tarefas de lançamento).
//
// Entrega dos relatórios: no macOS o sistema junta as métricas de um dia inteiro e entrega o MetricReport uma vez por
// dia (e o DiagnosticReport quando há um travamento, uma falha etc.), pelas sequências metricReports e
// diagnosticReports. O mOS não tem o serviço que agrega e entrega esses relatórios: as sequências existem, ficam
// abertas enquanto o gerenciador viver e terminam quando ele é liberado, sem nunca produzir um elemento. É o mesmo que
// um app vê no macOS antes do primeiro relatório do dia. Os valores (MetricReport, DiagnosticReport...) continuam
// completos e Codable: um relatório gravado em JSON lê de volta igual, e é assim que um app os guarda ou envia.

import Foundation
import os

// MARK: - unidades próprias

/// A luminância média dos pixels (APL), em porcentagem; a unidade base é "apl".
@objc(_TtC9MetricKit21AveragePixelLuminance)
final public class AveragePixelLuminance: Dimension, @unchecked Sendable {
    @objc override public static func baseUnit() -> AveragePixelLuminance {
        AveragePixelLuminance(symbol: "apl", converter: UnitConverterLinear(coefficient: 1))
    }
}

/// A razão entre o tempo de travadas (hitches) e o tempo de animação, em ms por s; a base é "ms per s".
@objc(_TtC9MetricKit14HitchTimeRatio)
final public class HitchTimeRatio: Dimension, @unchecked Sendable {
    @objc override public static func baseUnit() -> HitchTimeRatio {
        HitchTimeRatio(symbol: "ms per s", converter: UnitConverterLinear(coefficient: 1))
    }
}

/// O número de barras de sinal do celular; a base é "bars".
@objc(_TtC9MetricKit10SignalBars)
final public class SignalBars: Dimension, @unchecked Sendable {
    @objc override public static func baseUnit() -> SignalBars {
        SignalBars(symbol: "bars", converter: UnitConverterLinear(coefficient: 1))
    }
}

// MARK: - identificadores

extension CrashDiagnostic {
    public struct TerminationCategory: RawRepresentable, Hashable, Sendable, Codable, CustomStringConvertible {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public var description: String { rawValue }

        public static let badAccess = TerminationCategory(rawValue: "badAccess")
        public static let abnormal = TerminationCategory(rawValue: "abnormal")
        public static let illegalInstruction = TerminationCategory(rawValue: "illegalInstruction")
        public static let watchdog = TerminationCategory(rawValue: "watchdog")
        public static let taskTimeout = TerminationCategory(rawValue: "taskTimeout")
        public static let fileLock = TerminationCategory(rawValue: "fileLock")
    }

    public struct TerminationReason: RawRepresentable, Hashable, Sendable, Codable, CustomStringConvertible {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public var description: String { rawValue }
    }
}

public struct MetricGroup: RawRepresentable, Sendable, Codable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let cpu = MetricGroup(rawValue: "cpu")
    public static let memory = MetricGroup(rawValue: "memory")
    public static let diskIO = MetricGroup(rawValue: "diskIO")
    public static let networkTransfer = MetricGroup(rawValue: "networkTransfer")
    public static let display = MetricGroup(rawValue: "display")
    public static let animation = MetricGroup(rawValue: "animation")
    public static let applicationResponsiveness = MetricGroup(rawValue: "applicationResponsiveness")
    public static let cellularCondition = MetricGroup(rawValue: "cellularCondition")
    public static let locationActivity = MetricGroup(rawValue: "locationActivity")
    public static let gpu = MetricGroup(rawValue: "gpu")
    public static let signpost = MetricGroup(rawValue: "signpost")
    public static let appLaunch = MetricGroup(rawValue: "appLaunch")
    public static let appRuntime = MetricGroup(rawValue: "appRuntime")
    public static let appTermination = MetricGroup(rawValue: "appTermination")
    public static let diskSpaceUsage = MetricGroup(rawValue: "diskSpaceUsage")
    public static let frameStatistics = MetricGroup(rawValue: "frameStatistics")
}

public struct LaunchTaskID: RawRepresentable, Hashable, Sendable, CustomStringConvertible, ExpressibleByStringLiteral {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
    public init(stringLiteral value: String) { rawValue = value }
    public var description: String { rawValue }
}

public struct StateReportingDomain: RawRepresentable, Hashable, Sendable, Codable, CustomStringConvertible,
                                    ExpressibleByStringLiteral {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
    public init(stringLiteral value: String) { rawValue = value }
    public var description: String { rawValue }
}

extension StateReportingDomain: CodingKeyRepresentable {
    struct _Chave: CodingKey {
        var stringValue: String
        var intValue: Int? { nil }
        init(stringValue: String) { self.stringValue = stringValue }
        init?(intValue: Int) { return nil }
    }

    public init?<T>(codingKey: T) where T: CodingKey { rawValue = codingKey.stringValue }

    // um valor único (a String do domínio), como o RawRepresentable codificaria
    public init(from decoder: any Decoder) throws {
        rawValue = try decoder.singleValueContainer().decode(String.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }
    public var codingKey: any CodingKey { _Chave(stringValue: rawValue) }
}

// MARK: - pilhas de chamada

extension CallStackTree {
    /// visita os quadros em profundidade, na ordem de cada thread
    public func forEachFrame(_ body: (CallStackFrame) throws -> Void) rethrows {
        func visita(_ f: CallStackFrame) throws {
            try body(f)
            for s in f.subFrames { try visita(s) }
        }
        for t in callStackThreads {
            for f in t.rootFrames { try visita(f) }
        }
    }
}

extension CallStackFrame {
    /// o nome do binário do quadro, pela tabela binaryInfo da árvore
    public func binaryName(from tree: CallStackTree) -> String? {
        guard let u = binaryUUID else { return nil }
        return tree.binaryInfo[u]?.name
    }
}

// MARK: - resultados

public enum DiagnosticResult: Sendable, Codable, Hashable {
    case crash(CrashDiagnostic)
    case hang(HangDiagnostic)
    case cpuException(CPUExceptionDiagnostic)
    case diskWriteException(DiskWriteExceptionDiagnostic)
    case appLaunch(AppLaunchDiagnostic)
    case memoryException(MemoryExceptionDiagnostic)
}

public enum MetricResult: Sendable, Codable, Hashable {
    case hangTime(HangTimeMetric)
    case hitchTime(HitchTimeMetric)
    case foregroundTermination(ForegroundTerminationMetric)
    case backgroundTermination(BackgroundTerminationMetric)
    case signpostInterval(SignpostIntervalMetric)
    case locationActivityTime(LocationActivityTimeMetric)
    case totalForegroundTime(TotalForegroundTimeMetric)
    case totalBackgroundTime(TotalBackgroundTimeMetric)
    case totalBackgroundAudioTime(TotalBackgroundAudioTimeMetric)
    case totalBackgroundLocationTime(TotalBackgroundLocationTimeMetric)
    case cpuTime(CPUTimeMetric)
    case cpuInstructionsCount(CPUInstructionsCountMetric)
    case peakMemory(PeakMemoryMetric)
    case suspendedMemory(SuspendedMemoryMetric)
    case totalWiFiUpload(TotalWiFiUploadMetric)
    case totalWiFiDownload(TotalWiFiDownloadMetric)
    case totalCellularUpload(TotalCellularUploadMetric)
    case totalCellularDownload(TotalCellularDownloadMetric)
    case logicalDiskWrites(LogicalDiskWritesMetric)
    case pixelLuminance(PixelLuminanceMetric)
    case gpuTime(GPUTimeMetric)
    case cellularConditionTime(CellularConditionTimeMetric)
    case timeToFirstDraw(TimeToFirstDrawMetric)
    case applicationResumeTime(ApplicationResumeTimeMetric)
    case optimizedTimeToFirstDraw(OptimizedTimeToFirstDrawMetric)
    case extendedLaunch(ExtendedLaunchMetric)
    case totalFileCount(TotalFileCountMetric)
    case totalFileSize(TotalFileSizeMetric)
    case totalDiskSpaceCapacity(TotalDiskSpaceCapacityMetric)
    case metalFrameRate(MetalFrameRateMetric)

    /// o grupo de métricas a que o resultado pertence
    public var metricGroup: MetricGroup {
        switch self {
        case .hangTime, .timeToFirstDraw, .applicationResumeTime, .optimizedTimeToFirstDraw: return .applicationResponsiveness
        case .extendedLaunch: return .appLaunch
        case .hitchTime: return .animation
        case .foregroundTermination, .backgroundTermination: return .appTermination
        case .signpostInterval: return .signpost
        case .locationActivityTime: return .locationActivity
        case .totalForegroundTime, .totalBackgroundTime, .totalBackgroundAudioTime, .totalBackgroundLocationTime:
            return .appRuntime
        case .cpuTime, .cpuInstructionsCount: return .cpu
        case .peakMemory, .suspendedMemory: return .memory
        case .totalWiFiUpload, .totalWiFiDownload, .totalCellularUpload, .totalCellularDownload: return .networkTransfer
        case .logicalDiskWrites: return .diskIO
        case .pixelLuminance: return .display
        case .gpuTime: return .gpu
        case .cellularConditionTime: return .cellularCondition
        case .totalFileCount, .totalFileSize, .totalDiskSpaceCapacity: return .diskSpaceUsage
        case .metalFrameRate: return .frameStatistics
        }
    }
}

// MARK: - agrupamentos dos relatórios

extension MetricReport {
    public enum EncodingFormat: Sendable, Equatable, Hashable {
        case `default`
        case byStateReportingDomain
    }

    /// a chave do userInfo do codificador que escolhe o formato (EncodingFormat)
    public static let encodingFormatKey = CodingUserInfoKey(rawValue: "MetricReport.EncodingFormat")!
}

extension Array where Element == MetricReport.StateEntry {
    /// as entradas por domínio de estado
    public var byStateReportingDomain: [StateReportingDomain: [MetricReport.StateEntry]] {
        Dictionary(grouping: self) { StateReportingDomain(rawValue: $0.state.domain) }
    }
}

extension Array where Element == MetricReport.IntervalEntry {
    /// o intervalo do dia inteiro: a soma das durações e a junção dos estados e dos valores dos intervalos
    public var fullDayEntry: MetricReport.IntervalEntry {
        var total = 0.0
        var estados: [MetricManager.ReportedState] = []
        var valores: [MetricResult] = []
        for e in self {
            total += e.duration.converted(to: .seconds).value
            for s in e.states where !estados.contains(s) { estados.append(s) }
            valores.append(contentsOf: e.values)
        }
        return MetricReport.IntervalEntry(states: estados, duration: Measurement(value: total, unit: .seconds),
                                          values: valores)
    }

    /// os estados de todos os intervalos, por domínio
    public var byStateReportingDomain: [StateReportingDomain: [MetricManager.ReportedState]] {
        var r: [StateReportingDomain: [MetricManager.ReportedState]] = [:]
        for e in self {
            for s in e.states {
                let d = StateReportingDomain(rawValue: s.domain)
                if !(r[d]?.contains(s) ?? false) { r[d, default: []].append(s) }
            }
        }
        return r
    }
}

// MARK: - MetricManager

final public class MetricManager: @unchecked Sendable {
    let _dominios: Set<StateReportingDomain>
    let _trava = _MOSTrava()
    var _fins: [() -> Void] = []
    var _tarefas: [LaunchTaskID: Bool] = [:]

    /// os relatórios de métricas (no macOS, um por dia); no mOS a sequência não produz elementos (ver o topo)
    final public var metricReports: some AsyncSequence<MetricReport, Never> { _sequencia(MetricReport.self) }

    /// os relatórios de diagnóstico (travamentos, falhas, exceções); no mOS a sequência não produz elementos
    final public var diagnosticReports: some AsyncSequence<DiagnosticReport, Never> { _sequencia(DiagnosticReport.self) }

    // a interface da Apple declara este init como convenience, mas o binário exporta a entrada de inicialização:
    // aqui ele é designado
    public init() { _dominios = [] }

    public init(enabledStateReportingDomains: Set<StateReportingDomain>) {
        _dominios = enabledStateReportingDomains
    }

    deinit {
        _trava.lock()
        let fins = _fins
        _fins = []
        _trava.unlock()
        for f in fins { f() }
    }

    func _sequencia<T: Sendable>(_: T.Type) -> AsyncStream<T> {
        let (s, c) = AsyncStream<T>.makeStream()
        _trava.lock()
        _fins.append { c.finish() }
        _trava.unlock()
        return s
    }

    /// o log dos signposts que o MetricKit agrega (subsistema "com.apple.metrickit.log")
    public static func logHandle(category: String) -> OSLog {
        _mosOSLog(subsystem: "com.apple.metrickit.log", category: category)
    }

    final public var enabledStateReportingDomains: Set<StateReportingDomain> { _dominios }

    public struct ReportedState: Sendable, Codable, Hashable {
        public let domain: String
        public let label: String
        public let duration: Measurement<UnitDuration>

        public func hash(into hasher: inout Hasher) {
            hasher.combine(domain)
            hasher.combine(label)
            duration.hash(into: &hasher)
        }
    }

    public struct LaunchTaskError: Error {
        public let taskID: LaunchTaskID
        public let reason: MetricManager.LaunchTaskError.Reason

        public enum Reason: Int, Sendable {
            case invalidID
            case maxCountExceeded
            case pastDeadline
            case duplicateTask
            case taskUnknown
            case internalFailure
        }
    }

    /// o máximo de tarefas de lançamento acompanhadas ao mesmo tempo (o do MetricKit)
    static let _maxTarefas = 16

    func _comeca(_ id: LaunchTaskID) -> LaunchTaskError.Reason? {
        if id.rawValue.isEmpty { return .invalidID }
        _trava.lock()
        defer { _trava.unlock() }
        if _tarefas[id] != nil { return .duplicateTask }
        if _tarefas.count >= MetricManager._maxTarefas { return .maxCountExceeded }
        _tarefas[id] = true
        return nil
    }

    func _termina(_ id: LaunchTaskID) {
        _trava.lock()
        _tarefas[id] = nil
        _trava.unlock()
    }

    /// Acompanha uma tarefa que faz parte do lançamento do app (o tempo entra no ExtendedLaunchMetric no macOS).
    /// A operação sempre roda; um erro de acompanhamento (id vazio, repetido, tarefas demais) vai para onTrackingError.
    @MainActor final public func trackLaunchTask<Result, Failure>(
        id: LaunchTaskID, onTrackingError: ((MetricManager.LaunchTaskError) -> Void)? = nil,
        _ operation: () async throws(Failure) -> Result
    ) async throws(Failure) -> Result where Failure: Error {
        let erro = _comeca(id)
        if let erro { onTrackingError?(LaunchTaskError(taskID: id, reason: erro)) }
        defer { if erro == nil { _termina(id) } }
        return try await operation()
    }

    @MainActor final public func trackLaunchTask<Result, Failure>(
        id: LaunchTaskID, onTrackingError: ((MetricManager.LaunchTaskError) -> Void)? = nil,
        _ operation: () throws(Failure) -> Result
    ) throws(Failure) -> Result where Failure: Error {
        let erro = _comeca(id)
        if let erro { onTrackingError?(LaunchTaskError(taskID: id, reason: erro)) }
        defer { if erro == nil { _termina(id) } }
        return try operation()
    }
}

/// uma trava simples sobre o pthread_mutex do libSystem (o Foundation do SDK do mOS não declara o NSLock)
final class _MOSTrava: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() {
        m = .allocate(capacity: 1)
        pthread_mutex_init(m, nil)
    }
    deinit {
        pthread_mutex_destroy(m)
        m.deallocate()
    }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

// MARK: - signposts com métricas

/// Remove as anotações de privacidade do os_log ("%{public, signpost:metrics}@" vira "%@").
func _mosSemAnotacoes(_ f: StaticString) -> String {
    var r = ""
    var dentro = false
    var antes: Character = " "
    for c in f.description {
        if dentro { if c == "}" { dentro = false }; continue }
        if c == "{" && antes == "%" { dentro = true; continue }
        r.append(c)
        antes = c
    }
    return r
}

func _mosSignpostComMetricas(_ type: os_signpost_type_t, _ dso: UnsafeRawPointer, _ log: OSLog, _ name: StaticString,
                             _ id: OSSignpostID, _ format: StaticString, _ arguments: [any CVarArg]) {
    // No macOS o argumento padrão é o instantâneo das métricas do processo (_MXSignpostMetricsSnapshot), que o
    // agregador do MetricKit lê; o mOS não tem esse agregador, então o padrão é sem argumentos e o signpost sai sem
    // mensagem. Com argumentos do chamador, a mensagem é formatada como no os_log.
    if arguments.isEmpty {
        // sem o instantâneo, o texto fixo do formato (por exemplo "isAnimation=YES") continua na mensagem
        let fixo = _mosSemAnotacoes(format).replacingOccurrences(of: "%@", with: "")
            .trimmingCharacters(in: .whitespacesAndNewlines)
        if fixo.isEmpty {
            os_signpost(type, dso: dso, log: log, name: name, signpostID: id)
        } else {
            os_signpost(type, dso: dso, log: log, name: name, signpostID: id, "%@", NSString(string: fixo))
        }
        return
    }
    let f = NSString(string: _mosSemAnotacoes(format))
    let msg = withVaList(arguments) { NSString(format: f, arguments: $0) }
    os_signpost(type, dso: dso, log: log, name: name, signpostID: id, "%@", msg)
}

public func mxSignpost(_ type: os_signpost_type_t, dso: UnsafeRawPointer = #dsohandle, log: OSLog, name: StaticString,
                       signpostID: OSSignpostID = .exclusive, _ format: StaticString = "%{public, signpost:metrics}@",
                       _ arguments: [any CVarArg] = []) {
    _mosSignpostComMetricas(type, dso, log, name, signpostID, format, arguments)
}

/// o começo de um intervalo de animação (as travadas dele entram no HitchTimeMetric no macOS)
public func mxSignpostAnimationIntervalBegin(dso: UnsafeRawPointer = #dsohandle, log: OSLog, name: StaticString,
                                             signpostID: OSSignpostID = .exclusive,
                                             _ format: StaticString = "isAnimation=YES \n%{public, signpost:metrics}@",
                                             _ arguments: [any CVarArg] = []) {
    _mosSignpostComMetricas(.begin, dso, log, name, signpostID, format, arguments)
}
