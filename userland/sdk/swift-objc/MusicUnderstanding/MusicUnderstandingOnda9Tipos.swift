// mOS — MusicUnderstanding (onda 9): os tipos de resultado do MusicUnderstanding do macOS 27 (AnalysisType,
// SessionResult, LoudnessResult, RhythmResult, KeyResult, PaceResult, StructureResult, InstrumentActivityResult,
// RangedValue/TimedValue e MusicUnderstandingError), com as assinaturas do MusicUnderstanding.swiftinterface do SDK.
// A análise (CPU, sem modelo) fica em MusicUnderstandingOnda9Analise.swift.
//
// O CMTime/CMTimeRange do CoreMedia do mOS não é Codable; os tipos daqui codificam os tempos com as chaves dos campos
// (value, timescale, flags, epoch; start, duration).

@_exported import AVFAudio
@_exported import AVFoundation
@_exported import CoreML
@_exported import CoreMedia
import Foundation

// ---------------------------------------------------------------- codificação dos tempos

internal enum _MUTimeKey: String, CodingKey { case value, timescale, flags, epoch }
internal enum _MURangeKey: String, CodingKey { case start, duration }

internal struct _MUStringKey: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

internal func _muEncode(_ t: CMTime, to enc: any Encoder) throws {
    var c = enc.container(keyedBy: _MUTimeKey.self)
    try c.encode(t.value, forKey: .value)
    try c.encode(t.timescale, forKey: .timescale)
    try c.encode(UInt32(t.flags), forKey: .flags)
    try c.encode(t.epoch, forKey: .epoch)
}

internal func _muDecodeTime(from dec: any Decoder) throws -> CMTime {
    let c = try dec.container(keyedBy: _MUTimeKey.self)
    var t = CMTimeMake(try c.decode(Int64.self, forKey: .value), try c.decode(Int32.self, forKey: .timescale))
    t.flags = CMTimeFlags(try c.decode(UInt32.self, forKey: .flags))
    t.epoch = try c.decode(Int64.self, forKey: .epoch)
    return t
}

internal struct _MUTimeBox: Codable {
    var t: CMTime
    init(_ t: CMTime) { self.t = t }
    init(from decoder: any Decoder) throws { t = try _muDecodeTime(from: decoder) }
    func encode(to encoder: any Encoder) throws { try _muEncode(t, to: encoder) }
}

internal struct _MURangeBox: Codable {
    var r: CMTimeRange
    init(_ r: CMTimeRange) { self.r = r }
    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _MURangeKey.self)
        r = CMTimeRangeMake(try c.decode(_MUTimeBox.self, forKey: .start).t, try c.decode(_MUTimeBox.self, forKey: .duration).t)
    }
    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MURangeKey.self)
        try c.encode(_MUTimeBox(r.start), forKey: .start)
        try c.encode(_MUTimeBox(r.duration), forKey: .duration)
    }
}

internal func _muSame(_ a: CMTime, _ b: CMTime) -> Bool {
    a.value == b.value && a.timescale == b.timescale && a.flags == b.flags && a.epoch == b.epoch
}

internal func _muSame(_ a: CMTimeRange, _ b: CMTimeRange) -> Bool { _muSame(a.start, b.start) && _muSame(a.duration, b.duration) }

// ---------------------------------------------------------------- AnalysisType

public struct AnalysisType: Hashable, Sendable, Codable {
    public let rawValue: String

    internal init(_rawValue: String) { rawValue = _rawValue }

    public static let instrumentActivity = AnalysisType(_rawValue: "instrumentActivity")
    public static let loudness = AnalysisType(_rawValue: "loudness")
    public static let pace = AnalysisType(_rawValue: "pace")
    public static let rhythm = AnalysisType(_rawValue: "rhythm")
    public static let structure = AnalysisType(_rawValue: "structure")
    public static let key = AnalysisType(_rawValue: "key")

    public static func == (a: AnalysisType, b: AnalysisType) -> Bool { a.rawValue == b.rawValue }

    public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }

    public init(from decoder: any Decoder) throws {
        rawValue = try decoder.singleValueContainer().decode(String.self)
    }
}

// ---------------------------------------------------------------- resultados

public struct StructureResult: Codable, Sendable {
    public let sections: [CMTimeRange]
    public let segments: [CMTimeRange]
    public let phrases: [CMTimeRange]

    internal init(sections: [CMTimeRange], segments: [CMTimeRange], phrases: [CMTimeRange]) {
        self.sections = sections; self.segments = segments; self.phrases = phrases
    }

    private enum CodingKeys: String, CodingKey { case sections, segments, phrases }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        sections = try c.decode([_MURangeBox].self, forKey: .sections).map(\.r)
        segments = try c.decode([_MURangeBox].self, forKey: .segments).map(\.r)
        phrases = try c.decode([_MURangeBox].self, forKey: .phrases).map(\.r)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(sections.map(_MURangeBox.init), forKey: .sections)
        try c.encode(segments.map(_MURangeBox.init), forKey: .segments)
        try c.encode(phrases.map(_MURangeBox.init), forKey: .phrases)
    }
}

public struct PaceResult: Codable, Sendable {
    public let ranges: [MusicUnderstandingSession.RangedValue<Double>]

    internal init(ranges: [MusicUnderstandingSession.RangedValue<Double>]) { self.ranges = ranges }

    private enum CodingKeys: String, CodingKey { case ranges }

    public init(from decoder: any Decoder) throws {
        ranges = try decoder.container(keyedBy: CodingKeys.self).decode([MusicUnderstandingSession.RangedValue<Double>].self, forKey: .ranges)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(ranges, forKey: .ranges)
    }
}

public struct LoudnessResult: Codable, Sendable {
    public let integrated: MusicUnderstandingSession.TimedValue<Float>
    public let momentary: [MusicUnderstandingSession.TimedValue<Float>]
    public let shortTerm: [MusicUnderstandingSession.TimedValue<Float>]
    public let peak: MusicUnderstandingSession.TimedValue<Float>

    internal init(integrated: MusicUnderstandingSession.TimedValue<Float>, momentary: [MusicUnderstandingSession.TimedValue<Float>],
                  shortTerm: [MusicUnderstandingSession.TimedValue<Float>], peak: MusicUnderstandingSession.TimedValue<Float>) {
        self.integrated = integrated; self.momentary = momentary; self.shortTerm = shortTerm; self.peak = peak
    }

    private enum CodingKeys: String, CodingKey { case integrated, momentary, shortTerm, peak }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        integrated = try c.decode(MusicUnderstandingSession.TimedValue<Float>.self, forKey: .integrated)
        momentary = try c.decode([MusicUnderstandingSession.TimedValue<Float>].self, forKey: .momentary)
        shortTerm = try c.decode([MusicUnderstandingSession.TimedValue<Float>].self, forKey: .shortTerm)
        peak = try c.decode(MusicUnderstandingSession.TimedValue<Float>.self, forKey: .peak)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(integrated, forKey: .integrated)
        try c.encode(momentary, forKey: .momentary)
        try c.encode(shortTerm, forKey: .shortTerm)
        try c.encode(peak, forKey: .peak)
    }
}

public enum MusicUnderstandingError: Error {
    case sessionInProgress
    case emptyAnalysisSet
    case invalidAsset
    case hasProtectedContent
    case internalError
}

extension MusicUnderstandingError: Equatable {}

extension MusicUnderstandingError: Hashable {}

public struct RhythmResult: Codable, Sendable {
    public let beats: [CMTime]
    public let bars: [CMTime]
    public let beatsPerMinute: Float?

    internal init(beats: [CMTime], bars: [CMTime], beatsPerMinute: Float?) {
        self.beats = beats; self.bars = bars; self.beatsPerMinute = beatsPerMinute
    }

    private enum CodingKeys: String, CodingKey { case beats, bars, beatsPerMinute }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        beats = try c.decode([_MUTimeBox].self, forKey: .beats).map(\.t)
        bars = try c.decode([_MUTimeBox].self, forKey: .bars).map(\.t)
        beatsPerMinute = try c.decodeIfPresent(Float.self, forKey: .beatsPerMinute)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(beats.map(_MUTimeBox.init), forKey: .beats)
        try c.encode(bars.map(_MUTimeBox.init), forKey: .bars)
        try c.encodeIfPresent(beatsPerMinute, forKey: .beatsPerMinute)
    }
}

public struct KeyResult: Codable, Sendable {
    public let ranges: [MusicUnderstandingSession.RangedValue<KeyResult.KeySignature>]

    internal init(ranges: [MusicUnderstandingSession.RangedValue<KeyResult.KeySignature>]) { self.ranges = ranges }

    public struct KeySignature: Codable, Hashable, Sendable {
        public let tonic: KeyResult.Tonic
        public let mode: KeyResult.Mode

        internal init(tonic: KeyResult.Tonic, mode: KeyResult.Mode) { self.tonic = tonic; self.mode = mode }

        public static func == (a: KeySignature, b: KeySignature) -> Bool { a.tonic == b.tonic && a.mode == b.mode }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(tonic)
            hasher.combine(mode)
        }

        private enum CodingKeys: String, CodingKey { case tonic, mode }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(tonic, forKey: .tonic)
            try c.encode(mode, forKey: .mode)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            tonic = try c.decode(KeyResult.Tonic.self, forKey: .tonic)
            mode = try c.decode(KeyResult.Mode.self, forKey: .mode)
        }
    }

    private enum CodingKeys: String, CodingKey { case ranges }

    public init(from decoder: any Decoder) throws {
        ranges = try decoder.container(keyedBy: CodingKeys.self).decode([MusicUnderstandingSession.RangedValue<KeySignature>].self, forKey: .ranges)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(ranges, forKey: .ranges)
    }
}

extension KeyResult {
    @frozen public enum Tonic: String, Codable, Hashable, Sendable {
        case aFlat
        case aSharp
        case a
        case bFlat
        case b
        case c
        case cSharp
        case d
        case dFlat
        case dSharp
        case eFlat
        case e
        case f
        case fSharp
        case g
        case gFlat
        case gSharp
    }

    public enum Mode: String, Codable, Hashable, Sendable {
        case major, minor
    }
}

extension KeyResult.Tonic: BitwiseCopyable {}

// ---------------------------------------------------------------- RangedValue, TimedValue, SessionResult

extension MusicUnderstandingSession {
    public struct SessionResult: Codable, Sendable {
        public let instrumentActivity: InstrumentActivityResult?
        public let key: KeyResult?
        public let loudness: LoudnessResult?
        public let pace: PaceResult?
        public let rhythm: RhythmResult?
        public let structure: StructureResult?

        internal init(instrumentActivity: InstrumentActivityResult?, key: KeyResult?, loudness: LoudnessResult?,
                      pace: PaceResult?, rhythm: RhythmResult?, structure: StructureResult?) {
            self.instrumentActivity = instrumentActivity; self.key = key; self.loudness = loudness
            self.pace = pace; self.rhythm = rhythm; self.structure = structure
        }

        private enum CodingKeys: String, CodingKey { case instrumentActivity, key, loudness, pace, rhythm, structure }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encodeIfPresent(instrumentActivity, forKey: .instrumentActivity)
            try c.encodeIfPresent(key, forKey: .key)
            try c.encodeIfPresent(loudness, forKey: .loudness)
            try c.encodeIfPresent(pace, forKey: .pace)
            try c.encodeIfPresent(rhythm, forKey: .rhythm)
            try c.encodeIfPresent(structure, forKey: .structure)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            instrumentActivity = try c.decodeIfPresent(InstrumentActivityResult.self, forKey: .instrumentActivity)
            key = try c.decodeIfPresent(KeyResult.self, forKey: .key)
            loudness = try c.decodeIfPresent(LoudnessResult.self, forKey: .loudness)
            pace = try c.decodeIfPresent(PaceResult.self, forKey: .pace)
            rhythm = try c.decodeIfPresent(RhythmResult.self, forKey: .rhythm)
            structure = try c.decodeIfPresent(StructureResult.self, forKey: .structure)
        }
    }

    public struct RangedValue<Value>: Codable, Equatable, Sendable where Value: Decodable, Value: Encodable, Value: Equatable, Value: Sendable {
        public let range: CMTimeRange
        public let value: Value

        internal init(range: CMTimeRange, value: Value) { self.range = range; self.value = value }

        private enum CodingKeys: String, CodingKey { case range, value }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            range = try c.decode(_MURangeBox.self, forKey: .range).r
            value = try c.decode(Value.self, forKey: .value)
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(_MURangeBox(range), forKey: .range)
            try c.encode(value, forKey: .value)
        }

        public static func == (a: RangedValue<Value>, b: RangedValue<Value>) -> Bool {
            _muSame(a.range, b.range) && a.value == b.value
        }
    }

    public struct TimedValue<Value>: Codable, Equatable, Sendable where Value: Decodable, Value: Encodable, Value: Equatable, Value: Sendable {
        public let time: CMTime
        public let value: Value

        internal init(time: CMTime, value: Value) { self.time = time; self.value = value }

        private enum CodingKeys: String, CodingKey { case time, value }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            time = try c.decode(_MUTimeBox.self, forKey: .time).t
            value = try c.decode(Value.self, forKey: .value)
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(_MUTimeBox(time), forKey: .time)
            try c.encode(value, forKey: .value)
        }

        public static func == (a: TimedValue<Value>, b: TimedValue<Value>) -> Bool {
            _muSame(a.time, b.time) && a.value == b.value
        }
    }
}

// ---------------------------------------------------------------- InstrumentActivityResult

public struct InstrumentActivityResult: Codable, Sendable {
    public let ranges: [InstrumentActivityResult.Instrument: [CMTimeRange]]
    public let activity: [InstrumentActivityResult.Instrument: [MusicUnderstandingSession.TimedValue<Float>]]

    internal init(ranges: [Instrument: [CMTimeRange]], activity: [Instrument: [MusicUnderstandingSession.TimedValue<Float>]]) {
        self.ranges = ranges; self.activity = activity
    }

    private enum CodingKeys: String, CodingKey { case ranges, activity }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let r = try c.nestedContainer(keyedBy: _MUStringKey.self, forKey: .ranges)
        var rs: [Instrument: [CMTimeRange]] = [:]
        for k in r.allKeys { rs[Instrument(_rawValue: k.stringValue)] = try r.decode([_MURangeBox].self, forKey: k).map(\.r) }
        ranges = rs
        let a = try c.nestedContainer(keyedBy: _MUStringKey.self, forKey: .activity)
        var ac: [Instrument: [MusicUnderstandingSession.TimedValue<Float>]] = [:]
        for k in a.allKeys { ac[Instrument(_rawValue: k.stringValue)] = try a.decode([MusicUnderstandingSession.TimedValue<Float>].self, forKey: k) }
        activity = ac
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        var r = c.nestedContainer(keyedBy: _MUStringKey.self, forKey: .ranges)
        for (k, v) in ranges { try r.encode(v.map(_MURangeBox.init), forKey: _MUStringKey(stringValue: k.rawValue)) }
        var a = c.nestedContainer(keyedBy: _MUStringKey.self, forKey: .activity)
        for (k, v) in activity { try a.encode(v, forKey: _MUStringKey(stringValue: k.rawValue)) }
    }
}

extension InstrumentActivityResult {
    public struct Instrument: Hashable, Sendable, Codable {
        public let rawValue: String

        internal init(_rawValue: String) { rawValue = _rawValue }

        public static let vocal = Instrument(_rawValue: "vocal")
        public static let drum = Instrument(_rawValue: "drum")
        public static let bass = Instrument(_rawValue: "bass")
        public static let other = Instrument(_rawValue: "other")

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(rawValue)
        }

        public init(from decoder: any Decoder) throws {
            rawValue = try decoder.singleValueContainer().decode(String.self)
        }
    }
}

extension InstrumentActivityResult.Instrument: Equatable {
    public static func == (lhs: InstrumentActivityResult.Instrument, rhs: InstrumentActivityResult.Instrument) -> Bool {
        lhs.rawValue == rhs.rawValue
    }

    public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }
}

extension InstrumentActivityResult.Instrument: CodingKeyRepresentable {
    public var codingKey: any CodingKey { _MUStringKey(stringValue: rawValue) }

    public init?<T>(codingKey: T) where T: CodingKey { self.init(_rawValue: codingKey.stringValue) }
}
