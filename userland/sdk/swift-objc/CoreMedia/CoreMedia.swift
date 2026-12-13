// mOS — overlay Swift do CoreMedia (no SDK da Apple ele mora dentro do próprio framework, por isso sai em
// /System/Library/Frameworks/CoreMedia.framework/Versions/A/CoreMedia; tools/build-swift-overlays-sdk.sh). Assinaturas
// do overlay da Apple, para os nomes mangled ($sSo6CMTimea9CoreMediaE...) saírem iguais; por baixo, as funções CMTime*
// do libSystem (cmtime.c). Por enquanto: CMTime e CMTimeRange. CMSampleBuffer/CMBlockBuffer/anexos ainda não.
@_exported import CoreMedia

// ---------------------------------------------------------------- CMTime

extension CMTime {
    public init(seconds: Double, preferredTimescale: CMTimeScale) {
        self = CMTimeMakeWithSeconds(seconds, preferredTimescale)
    }

    public init(value: CMTimeValue, timescale: CMTimeScale) {
        self = CMTimeMake(value, timescale)
    }
}

extension CMTime {
    public var isValid: Bool { flags & CMTimeFlags(kCMTimeFlags_Valid) != 0 }
    public var isPositiveInfinity: Bool { isValid && flags & CMTimeFlags(kCMTimeFlags_PositiveInfinity) != 0 }
    public var isNegativeInfinity: Bool { isValid && flags & CMTimeFlags(kCMTimeFlags_NegativeInfinity) != 0 }
    public var isIndefinite: Bool { isValid && flags & CMTimeFlags(kCMTimeFlags_Indefinite) != 0 }
    public var isNumeric: Bool {
        flags & (CMTimeFlags(kCMTimeFlags_Valid) | CMTimeFlags(kCMTimeFlags_ImpliedValueFlagsMask)) ==
            CMTimeFlags(kCMTimeFlags_Valid)
    }
    public var hasBeenRounded: Bool { isNumeric && flags & CMTimeFlags(kCMTimeFlags_HasBeenRounded) != 0 }
    public var seconds: Double { CMTimeGetSeconds(self) }

    public func convertScale(_ newTimescale: Int32, method: CMTimeRoundingMethod) -> CMTime {
        CMTimeConvertScale(self, newTimescale, method)
    }
}

public func CMTIME_IS_VALID(_ time: CMTime) -> Bool { time.isValid }
public func CMTIME_IS_INVALID(_ time: CMTime) -> Bool { !time.isValid }
public func CMTIME_IS_POSITIVEINFINITY(_ time: CMTime) -> Bool { time.isPositiveInfinity }
public func CMTIME_IS_NEGATIVEINFINITY(_ time: CMTime) -> Bool { time.isNegativeInfinity }
public func CMTIME_IS_INDEFINITE(_ time: CMTime) -> Bool { time.isIndefinite }
public func CMTIME_IS_NUMERIC(_ time: CMTime) -> Bool { time.isNumeric }
public func CMTIME_HAS_BEEN_ROUNDED(_ time: CMTime) -> Bool { time.hasBeenRounded }

extension CMTime {
    public static func + (addend1: CMTime, addend2: CMTime) -> CMTime { CMTimeAdd(addend1, addend2) }
    public static func - (minuend: CMTime, subtrahend: CMTime) -> CMTime { CMTimeSubtract(minuend, subtrahend) }
}

extension CMTime: Equatable, Comparable {
    public static func < (time1: CMTime, time2: CMTime) -> Bool { CMTimeCompare(time1, time2) < 0 }
    public static func <= (time1: CMTime, time2: CMTime) -> Bool { CMTimeCompare(time1, time2) <= 0 }
    public static func > (time1: CMTime, time2: CMTime) -> Bool { CMTimeCompare(time1, time2) > 0 }
    public static func >= (time1: CMTime, time2: CMTime) -> Bool { CMTimeCompare(time1, time2) >= 0 }
    public static func == (time1: CMTime, time2: CMTime) -> Bool { CMTimeCompare(time1, time2) == 0 }
    public static func != (time1: CMTime, time2: CMTime) -> Bool { !(time1 == time2) }
}

extension CMTime: Hashable {
    /// coerente com ==: tempos iguais em escalas diferentes (1/2 e 2/4) dão o mesmo hash, porque o hash é dos segundos;
    /// os não numéricos entram pelas flags que os distinguem
    public func hash(into hasher: inout Hasher) {
        if isNumeric {
            hasher.combine(seconds)
        } else {
            hasher.combine(flags & CMTimeFlags(kCMTimeFlags_Valid | kCMTimeFlags_ImpliedValueFlagsMask))
        }
    }
}

// ---------------------------------------------------------------- CMTimeRange

extension CMTimeRange {
    public init(start: CMTime, end: CMTime) {
        self = CMTimeRangeFromTimeToTime(start, end)
    }

    public var isValid: Bool {
        start.isValid && duration.isValid && duration.epoch == 0 && duration.value >= 0
    }
    public var isIndefinite: Bool { isValid && (start.isIndefinite || duration.isIndefinite) }
    public var isEmpty: Bool { isValid && duration == .zero }
    public var end: CMTime { CMTimeRangeGetEnd(self) }

    public func union(_ otherRange: CMTimeRange) -> CMTimeRange { CMTimeRangeGetUnion(self, otherRange) }
    public func intersection(_ otherRange: CMTimeRange) -> CMTimeRange { CMTimeRangeGetIntersection(self, otherRange) }
    public func containsTime(_ time: CMTime) -> Bool { CMTimeRangeContainsTime(self, time) != 0 }
    public func containsTimeRange(_ range: CMTimeRange) -> Bool { CMTimeRangeContainsTimeRange(self, range) != 0 }
}

public func CMTIMERANGE_IS_VALID(_ range: CMTimeRange) -> Bool { range.isValid }
public func CMTIMERANGE_IS_INVALID(_ range: CMTimeRange) -> Bool { !range.isValid }
public func CMTIMERANGE_IS_INDEFINITE(_ range: CMTimeRange) -> Bool { range.isIndefinite }
public func CMTIMERANGE_IS_EMPTY(_ range: CMTimeRange) -> Bool { range.isEmpty }

extension CMTimeRange: Equatable {
    public static func == (range1: CMTimeRange, range2: CMTimeRange) -> Bool { CMTimeRangeEqual(range1, range2) != 0 }
    public static func != (range1: CMTimeRange, range2: CMTimeRange) -> Bool { !(range1 == range2) }
}

extension CMTimeRange: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(start)
        hasher.combine(duration)
    }
}
