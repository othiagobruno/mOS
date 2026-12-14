// mOS — overlay Swift do CoreMedia, onda 7: CMClock, CMTimebase, CMSync e CMSyncProtocol, CMClock.StartTimePattern e
// os inits/ajustes do relógio de dispositivo de áudio. Assinaturas do overlay da Apple (CoreMedia.swiftinterface do
// SDK), para os nomes mangled saírem iguais; por baixo, as funções C de CMSync.h e CMAudioDeviceClock.h do libSystem
// (cmtime.c, openbot_cm.c, vscode_media.c), declaradas em include/CoreMedia_onda7.h.
// Ficam de fora, porque o overlay do CoreMedia é compilado sem o Foundation (tools/build-swift-overlays-sdk.sh): as
// structs Error (estáticos NSError), os timers Timer/RunLoop, os timers DispatchSourceTimer, as NSNotification.Name
// (effectiveRateChanged, timeJumped) e o genlock (NotificationCenter.MainActorMessage).
// Os métodos que lançam devolvem _CMOSStatusError (CMFormatDescriptionOnda5.swift): vira NSError com
// NSOSStatusErrorDomain e o OSStatus da função C, como no macOS.
import CoreFoundation

// os códigos de CMSync.h (Boolean do C chega como Bool)
internal let _cmClockErrorInvalidParameter: Int32 = -12746
internal let _cmTimebaseErrorInvalidParameter: Int32 = -12749

// ---------------------------------------------------------------- CMSync

public struct CMSync: Sendable {}

// ---------------------------------------------------------------- CMSyncProtocol

public protocol CMSyncProtocol: Sendable {
    func rate<T>(relativeTo clockOrTimebase: T) -> Double where T: CMSyncProtocol
    func rateAndAnchorTime<T>(relativeTo clockOrTimebase: T) throws
        -> (rate: Double, anchorTime: CMTime, referenceTime: CMTime) where T: CMSyncProtocol
    func convertTime<T>(_ time: CMTime, to clockOrTimebase: T) -> CMTime where T: CMSyncProtocol
    func mightDrift<T>(relativeTo clockOrTimebase: T) -> Bool where T: CMSyncProtocol
    var time: CMTime { get }
}

/// o CMClockOrTimebaseRef de um relógio ou timebase (os dois tipos que adotam o protocolo são objetos CF)
internal func _cmSyncRef<T: CMSyncProtocol>(_ x: T) -> CFTypeRef { x as AnyObject }

internal func _cmSyncRate(_ a: CFTypeRef, _ b: CFTypeRef) -> Double { CMSyncGetRelativeRate(a, b) }

internal func _cmSyncRateAndAnchor(_ a: CFTypeRef, _ b: CFTypeRef) throws
    -> (rate: Double, anchorTime: CMTime, referenceTime: CMTime)
{
    var rate: Float64 = 0
    var anchor = CMTime()
    var ref = CMTime()
    try _cmCheck(CMSyncGetRelativeRateAndAnchorTime(a, b, &rate, &anchor, &ref))
    return (rate, anchor, ref)
}

/// um CMClockOrTimebaseRef visto pelo protocolo: relógio ou timebase, pelo CFTypeID
internal func _cmSyncFromRef(_ o: CFTypeRef) -> any CMSyncProtocol {
    if CFGetTypeID(o) == CMTimebaseGetTypeID() { return unsafeBitCast(o, to: CMTimebase.self) }
    return unsafeBitCast(o, to: CMClock.self)
}

// ---------------------------------------------------------------- CMClock

extension CMClock {
    public static var typeID: CFTypeID { CMClockGetTypeID() }

    public static var hostTimeClock: CMClock { CMClockGetHostTimeClock() }

    public static func convertHostTimeToSystemUnits(_ hostTime: CMTime) -> UInt64 {
        CMClockConvertHostTimeToSystemUnits(hostTime)
    }

    public static func convertSystemUnitsToHostTime(_ systemUnits: UInt64) -> CMTime {
        CMClockMakeHostTimeFromSystemUnits(systemUnits)
    }

    public var time: CMTime { CMClockGetTime(self) }

    public func anchorTime() throws -> (anchorTime: CMTime, referenceTime: CMTime) {
        var a = CMTime()
        var r = CMTime()
        try _cmCheck(CMClockGetAnchorTime(self, &a, &r))
        return (a, r)
    }

    public func mightDrift(relativeTo otherClock: CMClock) -> Bool { CMClockMightDrift(self, otherClock) }

    public func invalidate() { CMClockInvalidate(self) }
}

extension CMClock: CMSyncProtocol {
    public func rate<T>(relativeTo relativeToClockOrTimebase: T) -> Double where T: CMSyncProtocol {
        _cmSyncRate(self, _cmSyncRef(relativeToClockOrTimebase))
    }

    public func rateAndAnchorTime<T>(relativeTo clockOrTimebase: T) throws
        -> (rate: Double, anchorTime: CMTime, referenceTime: CMTime) where T: CMSyncProtocol
    {
        try _cmSyncRateAndAnchor(self, _cmSyncRef(clockOrTimebase))
    }

    public func convertTime<T>(_ time: CMTime, to clockOrTimebase: T) -> CMTime where T: CMSyncProtocol {
        CMSyncConvertTime(time, self, _cmSyncRef(clockOrTimebase))
    }

    public func mightDrift<T>(relativeTo clockOrTimebase: T) -> Bool where T: CMSyncProtocol {
        CMSyncMightDrift(self, _cmSyncRef(clockOrTimebase))
    }
}

// o padrão de horários de início preferidos (relógios de hardware de vídeo); o relógio do host não tem um, e aí
// nextPreferredStartTimePattern() dá nil, como no macOS
extension CMClock {
    public var implementsPreferredStartTimePattern: Bool { CMClockImplementsGetPreferredStartTimePattern(self) }

    public struct StartTimePattern: Sendable, Hashable {
        public var clockStartTime: CMTime
        public var hostClockStartTime: CMTime
        public var deltaBetweenPreferredStartTimes: CMTime

        public init(clockStartTime: CMTime, hostClockStartTime: CMTime, deltaBetweenPreferredStartTimes: CMTime) {
            self.clockStartTime = clockStartTime
            self.hostClockStartTime = hostClockStartTime
            self.deltaBetweenPreferredStartTimes = deltaBetweenPreferredStartTimes
        }

        public static func == (a: StartTimePattern, b: StartTimePattern) -> Bool {
            a.clockStartTime == b.clockStartTime && a.hostClockStartTime == b.hostClockStartTime
                && a.deltaBetweenPreferredStartTimes == b.deltaBetweenPreferredStartTimes
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(clockStartTime)
            hasher.combine(hostClockStartTime)
            hasher.combine(deltaBetweenPreferredStartTimes)
        }
    }

    public func nextPreferredStartTimePattern() -> StartTimePattern? {
        var c = CMTime()
        var h = CMTime()
        var d = CMTime()
        guard CMClockGetPreferredStartTimePattern(self, &c, &h, &d) == 0 else { return nil }
        return StartTimePattern(clockStartTime: c, hostClockStartTime: h, deltaBetweenPreferredStartTimes: d)
    }
}

// ---------------------------------------------------------------- CMClock do dispositivo de áudio

public protocol _CMAudioDeviceClockInitTrampoline: _CMInitTrampoline where Self.T == CMClock {}

extension _CMAudioDeviceClockInitTrampoline {
    public init(audioDeviceUID: String?) throws {
        var out: CMClock?
        let uid: CFString? = audioDeviceUID.map { _cmCFString($0) }
        try _cmCheck(CMAudioDeviceClockCreate(nil, uid, &out))
        guard let c = out else { throw _CMOSStatusError(status: _cmClockErrorInvalidParameter) }
        self.init(referencing: c)
    }

    public init(audioDeviceID: AudioDeviceID) throws {
        var out: CMClock?
        try _cmCheck(CMAudioDeviceClockCreateFromAudioDeviceID(nil, audioDeviceID, &out))
        guard let c = out else { throw _CMOSStatusError(status: _cmClockErrorInvalidParameter) }
        self.init(referencing: c)
    }
}

extension CMClock: _CMAudioDeviceClockInitTrampoline {
    public typealias T = CMClock
}

extension CMClock {
    public func setAudioDeviceUID(_ deviceUID: String?) throws {
        let uid: CFString? = deviceUID.map { _cmCFString($0) }
        try _cmCheck(CMAudioDeviceClockSetAudioDeviceUID(self, uid))
    }

    public func setAudioDeviceID(_ deviceID: AudioDeviceID) throws {
        try _cmCheck(CMAudioDeviceClockSetAudioDeviceID(self, deviceID))
    }

    public func audioDevice() throws -> (deviceUID: String?, deviceID: AudioDeviceID, trackingDefaultDevice: Bool) {
        var uid: Unmanaged<CFString>?
        var dev: AudioDeviceID = 0
        var tracking: UInt8 = 0
        try _cmCheck(CMAudioDeviceClockGetAudioDevice(self, &uid, &dev, &tracking))
        return (uid.map { _cmString($0.takeUnretainedValue()) }, dev, tracking != 0)
    }
}

// ---------------------------------------------------------------- CMTimebase

public protocol _CMTimebaseInitTrampoline: _CMInitTrampoline where Self.T == CMTimebase {}

extension _CMTimebaseInitTrampoline {
    public init(sourceClock: CMClock) throws {
        var out: CMTimebase?
        try _cmCheck(CMTimebaseCreateWithSourceClock(nil, sourceClock, &out))
        guard let t = out else { throw _CMOSStatusError(status: _cmTimebaseErrorInvalidParameter) }
        self.init(referencing: t)
    }

    public init(masterClock: CMClock) throws { try self.init(sourceClock: masterClock) }

    public init(sourceTimebase: CMTimebase) throws {
        var out: CMTimebase?
        try _cmCheck(CMTimebaseCreateWithSourceTimebase(nil, sourceTimebase, &out))
        guard let t = out else { throw _CMOSStatusError(status: _cmTimebaseErrorInvalidParameter) }
        self.init(referencing: t)
    }

    public init(masterTimebase: CMTimebase) throws { try self.init(sourceTimebase: masterTimebase) }
}

extension CMTimebase: _CMTimebaseInitTrampoline {
    public typealias T = CMTimebase
}

extension CMTimebase {
    public static var typeID: CFTypeID { CMTimebaseGetTypeID() }

    public var sourceTimebase: CMTimebase? { CMTimebaseCopySourceTimebase(self) }
    public var masterTimebase: CMTimebase? { sourceTimebase }
    public var sourceClock: CMClock? { CMTimebaseCopySourceClock(self) }
    public var masterClock: CMClock? { sourceClock }

    /// a fonte imediata; ao trocar, um relógio ou um timebase (a troca que o CoreMedia recusa fica como estava)
    public var source: any CMSyncProtocol {
        get { _cmSyncFromRef(CMTimebaseCopySource(self)) }
        set {
            let o = _cmSyncRef(newValue)
            if CFGetTypeID(o) == CMTimebaseGetTypeID() {
                _ = CMTimebaseSetSourceTimebase(self, unsafeBitCast(o, to: CMTimebase.self))
            } else if CFGetTypeID(o) == CMClockGetTypeID() {
                _ = CMTimebaseSetSourceClock(self, unsafeBitCast(o, to: CMClock.self))
            }
        }
    }

    public var master: any CMSyncProtocol {
        get { source }
        set { source = newValue }
    }

    public var ultimateSourceClock: CMClock { CMTimebaseCopyUltimateSourceClock(self) }
    public var ultimateMasterClock: CMClock { ultimateSourceClock }

    public var time: CMTime { CMTimebaseGetTime(self) }

    public func time(withTimescale timescale: CMTimeScale, rounding: CMTimeRoundingMethod = .default) -> CMTime {
        CMTimebaseGetTimeWithTimeScale(self, timescale, rounding)
    }

    public func setTime(_ time: CMTime) throws { try _cmCheck(CMTimebaseSetTime(self, time)) }

    public func setAnchorTime(_ anchorTime: CMTime, referenceTime: CMTime) throws {
        try _cmCheck(CMTimebaseSetAnchorTime(self, anchorTime, referenceTime))
    }

    public var rate: Double { CMTimebaseGetRate(self) }

    public var timeAndRate: (time: CMTime, rate: Double) {
        var t = CMTime()
        var r: Float64 = 0
        _ = CMTimebaseGetTimeAndRate(self, &t, &r)
        return (t, r)
    }

    public func setRate(_ rate: Double) throws { try _cmCheck(CMTimebaseSetRate(self, rate)) }

    public func setRateAndAnchorTime(rate: Double, anchorTime: CMTime, referenceTime: CMTime) throws {
        try _cmCheck(CMTimebaseSetRateAndAnchorTime(self, rate, anchorTime, referenceTime))
    }

    public var effectiveRate: Double { CMTimebaseGetEffectiveRate(self) }

    /// kCMTimebaseVeryLongCFTimeInterval e kCMTimebaseFarFutureCFAbsoluteTime (macros de CMSync.h): 256 anos
    /// (var calculada: o static let numa extensão não emite o descritor de propriedade, que os apps importam)
    public static var veryLongTimeInterval: CFTimeInterval { 256.0 * 365.0 * 24.0 * 60.0 * 60.0 }
    public static var farFuture: CFAbsoluteTime { veryLongTimeInterval }

    public func notificationBarrier() throws { try _cmCheck(CMTimebaseNotificationBarrier(self)) }
}

extension CMTimebase {
    public struct NotificationKey: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
        public typealias RawValue = CFString
        public typealias _ObjectiveCType = CFString
        public var rawValue: CFString
        public init(rawValue: CFString) { self.rawValue = rawValue }

        public static let eventTime = NotificationKey(rawValue: kCMTimebaseNotificationKey_EventTime)
    }
}

extension CMTimebase: CMSyncProtocol {
    public func rate<T>(relativeTo relativeToClockOrTimebase: T) -> Double where T: CMSyncProtocol {
        _cmSyncRate(self, _cmSyncRef(relativeToClockOrTimebase))
    }

    public func rateAndAnchorTime<T>(relativeTo clockOrTimebase: T) throws
        -> (rate: Double, anchorTime: CMTime, referenceTime: CMTime) where T: CMSyncProtocol
    {
        try _cmSyncRateAndAnchor(self, _cmSyncRef(clockOrTimebase))
    }

    public func convertTime<T>(_ time: CMTime, to clockOrTimebase: T) -> CMTime where T: CMSyncProtocol {
        CMSyncConvertTime(time, self, _cmSyncRef(clockOrTimebase))
    }

    public func mightDrift<T>(relativeTo clockOrTimebase: T) -> Bool where T: CMSyncProtocol {
        CMSyncMightDrift(self, _cmSyncRef(clockOrTimebase))
    }
}
