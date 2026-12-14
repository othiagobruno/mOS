// mOS — MetricKit (Swift, macOS 27): os relatórios de métricas e de diagnóstico como valores Codable (gerado a
// partir da interface pública do SDK: os campos e as conformidades são os da Apple; as chaves do JSON são os nomes
// dos campos). Os relatórios chegam pelo MetricManager (MetricKitOnda7Gerente.swift).
// Fora: ReportedState.stableMetadata (o tipo ReportableMetadataValue é do módulo StateReporting, que o mOS não tem).

import Foundation

public struct AppLaunchDiagnostic: Sendable, Codable, Hashable {
    public let callStackTree: CallStackTree
    public let launchDuration: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        hasher.combine(callStackTree)
        launchDuration.hash(into: &hasher)
    }
}

public struct CPUExceptionDiagnostic: Sendable, Codable, Hashable {
    public let callStackTree: CallStackTree
    public let totalCPUTime: Measurement<UnitDuration>
    public let totalSampledTime: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        hasher.combine(callStackTree)
        totalCPUTime.hash(into: &hasher)
        totalSampledTime.hash(into: &hasher)
    }
}

public struct CrashDiagnostic: Sendable, Codable, Hashable {
    public let callStackTree: CallStackTree
    public let terminationReason: CrashDiagnostic.TerminationReason?
    public let virtualMemoryRegionInfo: String?
    public let exceptionType: Int?
    public let exceptionCode: UInt64?
    public let signal: Int?
    public let exceptionReason: CrashDiagnostic.ObjectiveCExceptionReason?
    public let terminationCategory: CrashDiagnostic.TerminationCategory?
}

extension CrashDiagnostic {
    public struct ObjectiveCExceptionReason: Sendable, Codable, Hashable {
        public let composedMessage: String
        public let formatString: String
        public let arguments: [String]
        public let exceptionType: String
        public let className: String
        public let exceptionName: String
    }
}

public struct DiskWriteExceptionDiagnostic: Sendable, Codable, Hashable {
    public let callStackTree: CallStackTree
    public let totalBytesWritten: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        hasher.combine(callStackTree)
        totalBytesWritten.hash(into: &hasher)
    }
}

public struct HangDiagnostic: Sendable, Codable, Hashable {
    public let callStackTree: CallStackTree
    public let hangDuration: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        hasher.combine(callStackTree)
        hangDuration.hash(into: &hasher)
    }
}

public struct MemoryExceptionDiagnostic: Sendable, Codable, Hashable {
    public let callStackTree: CallStackTree

    public init(callStackTree: CallStackTree) {
        self.callStackTree = callStackTree
    }
}

public struct CallStackTree: Sendable, Codable, Hashable {
    public let callStackThreads: ContiguousArray<CallStackThread>
    public let callStackPerThread: Bool
    public let binaryInfo: [UUID : CallStackTree.BinaryInfo]

    public init(callStackThreads: ContiguousArray<CallStackThread>, callStackPerThread: Bool, binaryInfo: [UUID : CallStackTree.BinaryInfo]) {
        self.callStackThreads = callStackThreads
        self.callStackPerThread = callStackPerThread
        self.binaryInfo = binaryInfo
    }
}

extension CallStackTree {
    public struct BinaryInfo: Sendable, Codable, Hashable {
        public let uuid: UUID
        public let name: String

        public init(uuid: UUID, name: String) {
            self.uuid = uuid
            self.name = name
        }
    }
}

public struct CallStackThread: Sendable, Codable, Hashable {
    public let rootFrames: ContiguousArray<CallStackFrame>
    public let threadAttributed: Bool?

    public init(rootFrames: ContiguousArray<CallStackFrame>, threadAttributed: Bool?) {
        self.rootFrames = rootFrames
        self.threadAttributed = threadAttributed
    }
}

public struct CallStackFrame: Sendable, Codable, Hashable {
    public let binaryUUID: UUID?
    public let address: UInt64?
    public let offsetIntoBinaryTextSegment: UInt64?
    public let sampleCount: Int?
    public let subFrames: ContiguousArray<CallStackFrame>

    public init(binaryUUID: UUID?, address: UInt64?, offsetIntoBinaryTextSegment: UInt64?, sampleCount: Int?, subFrames: ContiguousArray<CallStackFrame>) {
        self.binaryUUID = binaryUUID
        self.address = address
        self.offsetIntoBinaryTextSegment = offsetIntoBinaryTextSegment
        self.sampleCount = sampleCount
        self.subFrames = subFrames
    }
}

public struct DiagnosticReport: Sendable, Codable, Hashable {
    public let result: DiagnosticResult
    public let timeRange: DateInterval
    public let environment: DiagnosticReport.Environment
}

extension DiagnosticReport {
    public struct Environment: Sendable, Codable, Hashable {
        public let regionFormat: String
        public let osVersion: OSVersion
        public let deviceType: String
        public let platformArchitecture: String
        public let lowPowerModeEnabled: Bool
        public let isTestFlightApp: Bool
        public let applicationVersion: String
        public let applicationBuildVersion: String
        public let pid: pid_t?
        public let bundleIdentifier: String
        public let signpostData: [SignpostRecord]
        public let states: [MetricManager.ReportedState]
    }
}

public struct SignpostRecord: Sendable, Codable, Hashable {
    public let subsystem: String
    public let category: String
    public let name: String
    public let interval: DateInterval
}

public struct AverageStatistics<DimensionType>: Sendable, Codable, Hashable where DimensionType : Dimension  {
    public let average: Measurement<DimensionType>
    public let count: Int
    public let standardDeviation: Double?

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        average.hash(into: &hasher)
        hasher.combine(count)
        hasher.combine(standardDeviation)
    }
}

public struct Histogram<DimensionType>: Sendable, Codable, Hashable where DimensionType : Dimension  {
    public let buckets: [Histogram<DimensionType>.Bucket]
}

extension Histogram {
    public struct Bucket: Sendable, Codable, Hashable {
        public let lowerBound: Measurement<DimensionType>
        public let upperBound: Measurement<DimensionType>
        public let count: Int

        // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
        public func hash(into hasher: inout Hasher) {
            lowerBound.hash(into: &hasher)
            upperBound.hash(into: &hasher)
            hasher.combine(count)
        }
    }
}

public struct HitchTimeMetric: Sendable, Codable, Hashable {
    public let ratio: Measurement<HitchTimeRatio>
    public let totalHitchTime: Measurement<UnitDuration>
    public let totalAnimationTime: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        ratio.hash(into: &hasher)
        totalHitchTime.hash(into: &hasher)
        totalAnimationTime.hash(into: &hasher)
    }
}

public struct CPUInstructionsCountMetric: Sendable, Codable, Hashable {
    public let value: Int
}

public struct CPUTimeMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalDiskSpaceCapacityMetric: Sendable, Codable, Hashable {
    public let capacity: Measurement<UnitInformationStorage>
    public let spaceUsed: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        capacity.hash(into: &hasher)
        spaceUsed.hash(into: &hasher)
    }
}

public struct TotalFileCountMetric: Sendable, Codable, Hashable {
    public let binaryFileCount: Int
    public let dataFileCount: Int
}

public struct TotalFileSizeMetric: Sendable, Codable, Hashable {
    public let binaryFileSize: Measurement<UnitInformationStorage>
    public let cacheFolderSize: Measurement<UnitInformationStorage>
    public let cloneSize: Measurement<UnitInformationStorage>
    public let dataFileSize: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        binaryFileSize.hash(into: &hasher)
        cacheFolderSize.hash(into: &hasher)
        cloneSize.hash(into: &hasher)
        dataFileSize.hash(into: &hasher)
    }
}

public struct MetalFrameRateMetric: Sendable, Codable, Hashable {
    public let framesPerSecond: Measurement<UnitFrequency>
    public let frameCount: Int
    public let activeDrawingDuration: Measurement<UnitDuration>
    public let layerName: String

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        framesPerSecond.hash(into: &hasher)
        hasher.combine(frameCount)
        activeDrawingDuration.hash(into: &hasher)
        hasher.combine(layerName)
    }
}

public struct ApplicationResumeTimeMetric: Sendable, Codable, Hashable {
    public let histogram: Histogram<UnitDuration>
}

public struct ExtendedLaunchMetric: Sendable, Codable, Hashable {
    public let histogram: Histogram<UnitDuration>
}

public struct OptimizedTimeToFirstDrawMetric: Sendable, Codable, Hashable {
    public let histogram: Histogram<UnitDuration>
}

public struct TimeToFirstDrawMetric: Sendable, Codable, Hashable {
    public let histogram: Histogram<UnitDuration>
}

public struct PeakMemoryMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct SuspendedMemoryMetric: Sendable, Codable, Hashable {
    public let value: AverageStatistics<UnitInformationStorage>
}

public struct TotalCellularDownloadMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalCellularUploadMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalWiFiDownloadMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalWiFiUploadMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalBackgroundAudioTimeMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalBackgroundLocationTimeMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalBackgroundTimeMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct TotalForegroundTimeMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct BackgroundTerminationMetric: Sendable, Codable, Hashable {
    public let normalTerminationCount: Int
    public let memoryLimitTerminationCount: Int
    public let highCPUTerminationCount: Int
    public let systemPressureTerminationCount: Int
    public let badAccessTerminationCount: Int
    public let abnormalTerminationCount: Int
    public let illegalInstructionTerminationCount: Int
    public let watchdogTerminationCount: Int
    public let fileLockTerminationCount: Int
    public let taskTimeoutTerminationCount: Int
}

public struct ForegroundTerminationMetric: Sendable, Codable, Hashable {
    public let normalTerminationCount: Int
    public let memoryLimitTerminationCount: Int
    public let badAccessTerminationCount: Int
    public let abnormalTerminationCount: Int
    public let illegalInstructionTerminationCount: Int
    public let watchdogTerminationCount: Int
}

public struct CellularConditionTimeMetric: Sendable, Codable, Hashable {
    public let histogram: Histogram<SignalBars>
}

public struct GPUTimeMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct HangTimeMetric: Sendable, Codable, Hashable {
    public let histogram: Histogram<UnitDuration>
}

public struct LocationActivityTimeMetric: Sendable, Codable, Hashable {
    public let bestAccuracyForNavigation: Measurement<UnitDuration>
    public let bestAccuracy: Measurement<UnitDuration>
    public let tenMeters: Measurement<UnitDuration>
    public let oneHundredMeter: Measurement<UnitDuration>
    public let oneKilometer: Measurement<UnitDuration>
    public let threeKilometers: Measurement<UnitDuration>
    public let reducedAccuracy: Measurement<UnitDuration>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        bestAccuracyForNavigation.hash(into: &hasher)
        bestAccuracy.hash(into: &hasher)
        tenMeters.hash(into: &hasher)
        oneHundredMeter.hash(into: &hasher)
        oneKilometer.hash(into: &hasher)
        threeKilometers.hash(into: &hasher)
        reducedAccuracy.hash(into: &hasher)
    }
}

public struct LogicalDiskWritesMetric: Sendable, Codable, Hashable {
    public let value: Measurement<UnitInformationStorage>

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        value.hash(into: &hasher)
    }
}

public struct PixelLuminanceMetric: Sendable, Codable, Hashable {
    public let value: AverageStatistics<AveragePixelLuminance>
}

public struct SignpostIntervalMetric: Sendable, Codable, Hashable {
    public let signpostName: String
    public let signpostCategory: String
    public let totalCount: Int
    public let signpostDuration: Histogram<UnitDuration>
    public let averageMemory: AverageStatistics<UnitInformationStorage>?
    public let cpuTime: Measurement<UnitDuration>?
    public let logicalWrites: Measurement<UnitInformationStorage>?
    public let hitchTimeRatio: Measurement<HitchTimeRatio>?
    public let totalHitchTime: Measurement<UnitDuration>?
    public let totalAnimationTime: Measurement<UnitDuration>?

    // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
    public func hash(into hasher: inout Hasher) {
        hasher.combine(signpostName)
        hasher.combine(signpostCategory)
        hasher.combine(totalCount)
        hasher.combine(signpostDuration)
        hasher.combine(averageMemory)
        if let v = cpuTime { hasher.combine(true); v.hash(into: &hasher) } else { hasher.combine(false) }
        if let v = logicalWrites { hasher.combine(true); v.hash(into: &hasher) } else { hasher.combine(false) }
        if let v = hitchTimeRatio { hasher.combine(true); v.hash(into: &hasher) } else { hasher.combine(false) }
        if let v = totalHitchTime { hasher.combine(true); v.hash(into: &hasher) } else { hasher.combine(false) }
        if let v = totalAnimationTime { hasher.combine(true); v.hash(into: &hasher) } else { hasher.combine(false) }
    }
}

public struct MetricReport: Sendable, Codable, Hashable {
    public let stateEntries: [MetricReport.StateEntry]
    public let intervalEntries: [MetricReport.IntervalEntry]
    public let timeRange: DateInterval
    public let environment: MetricReport.Environment?
}

extension MetricReport {
    public struct Environment: Sendable, Codable, Hashable {
        public let regionFormat: String
        public let osVersion: OSVersion
        public let deviceType: String
        public let platformArchitecture: String
        public let lowPowerModeEnabled: Bool
        public let isTestFlightApp: Bool
        public let bundleIdentifier: String
        public let applicationBuildVersion: String
        public let latestApplicationVersion: String
        public let includesMultipleApplicationVersions: Bool
        public let hasExceededStateLimit: Bool
    }
}

extension MetricReport {
    public struct StateEntry: Sendable, Codable, Hashable {
        public let state: MetricManager.ReportedState
        public let values: [MetricResult]
    }
}

extension MetricReport {
    public struct IntervalEntry: Sendable, Codable, Hashable {
        public let states: [MetricManager.ReportedState]
        public let duration: Measurement<UnitDuration>
        public let values: [MetricResult]

        // Measurement não é Hashable no Foundation do mOS: o hash usa o hash(into:) dele
        public func hash(into hasher: inout Hasher) {
            hasher.combine(states)
            duration.hash(into: &hasher)
            hasher.combine(values)
        }
    }
}


public struct OSVersion: Sendable, Codable, Hashable {
    public let platform: String
    public let number: String
    public let buildNumber: String
}
