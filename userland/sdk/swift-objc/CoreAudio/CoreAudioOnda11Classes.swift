// mOS — onda 11: as subclasses de AudioHardwareObject (AudioHardwareSystem, Device, AggregateDevice, Clock, Stream,
// Control, Box, Plugin, Process, Tap) do overlay Swift do CoreAudio, cada propriedade sobre o seletor do
// AudioHardware.h da Apple no HAL do libSystem. O que o HAL do mOS não tem (caixas, plug-ins, o workgroup de IO)
// lança o AudioHardwareError que o HAL devolve, como num Mac em que o objeto não tem a propriedade.
import Foundation
import Dispatch

// ---------------------------------------------------------------- AudioHardwareSystem

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareSystem: AudioHardwareObject, @unchecked Sendable {
    public static let shared: AudioHardwareSystem = AudioHardwareSystem(id: _ca.system)

    open var devices: [AudioHardwareDevice] { get throws { try _ids("dev#").map(_caDispositivo) } }
    open var plugins: [AudioHardwarePlugin] { get throws { try _ids("plg#").map { AudioHardwarePlugin(id: $0) } } }
    open var boxes: [AudioHardwareBox] { get throws { try _ids("box#").map { AudioHardwareBox(id: $0) } } }
    open var clocks: [AudioHardwareClock] { get throws { try _ids("clk#").map { AudioHardwareClock(id: $0) } } }
    open var processes: [AudioHardwareProcess] { get throws { try _ids("prs#").map { AudioHardwareProcess(id: $0) } } }
    open var taps: [AudioHardwareTap] { get throws { try _ids("tps#").map { AudioHardwareTap(id: $0) } } }
    open var defaultInputDevice: AudioHardwareDevice? { get throws { _opDispositivo(try _u32("dIn ")) } }
    open var defaultOutputDevice: AudioHardwareDevice? { get throws { _opDispositivo(try _u32("dOut")) } }
    open var defaultSoundEffectsDevice: AudioHardwareDevice? { get throws { _opDispositivo(try _u32("sOut")) } }
    open var shouldMixStereoToMono: Bool { get throws { try _bool("stmo") } }
    open var isInitializingOrExiting: Bool { get throws { try _bool("inot") } }
    open var isProcessInputMuted: Bool { get throws { try _bool("pmin") } }
    open var allowsSleeping: Bool { get throws { try _bool("slep") } }
    open var allowsUnloading: Bool { get throws { try _bool("unld") } }
    open var allowsHogMode: Bool { get throws { try _bool("hogr") } }
    open var powerHint: AudioHardwarePowerHint { get throws { AudioHardwarePowerHint(rawValue: try _u32("powh")) ?? .none } }

    open func setDefaultInputDevice(_ device: AudioHardwareDevice) throws { try _set("dIn ", device.id) }
    open func setDefaultOutputDevice(_ device: AudioHardwareDevice) throws { try _set("dOut", device.id) }
    open func setDefaultSoundEffectsDevice(_ device: AudioHardwareDevice) throws { try _set("sOut", device.id) }
    open func setShouldMixStereoToMono(_ doMix: Bool) throws { try _set("stmo", UInt32(doMix ? 1 : 0)) }
    open func setIsProcessInputMuted(_ muted: Bool) throws { try _set("pmin", UInt32(muted ? 1 : 0)) }
    open func setAllowsSleeping(_ allowed: Bool) throws { try _set("slep", UInt32(allowed ? 1 : 0)) }
    open func setAllowsUnloading(_ allowed: Bool) throws { try _set("unld", UInt32(allowed ? 1 : 0)) }
    open func setAllowsHogMode(_ allowed: Bool) throws { try _set("hogr", UInt32(allowed ? 1 : 0)) }
    open func setPowerHint(_ hint: AudioHardwarePowerHint) throws { try _set("powh", hint.rawValue) }
    open func unload() throws { try _caCheck(AudioHardwareUnload()) }

    open func makeAggregateDevice(description: [String: Any]) throws -> AudioHardwareAggregateDevice? {
        var d: AudioObjectID = 0
        try _caCheck(AudioHardwareCreateAggregateDevice(description._bridgeToObjectiveC(), &d))
        return d == 0 ? nil : AudioHardwareAggregateDevice(id: d)
    }
    open func destroyAggregateDevice(_ device: AudioHardwareAggregateDevice) throws {
        try _caCheck(AudioHardwareDestroyAggregateDevice(device.id))
    }
    open func makeProcessTap(description: CATapDescription) throws -> AudioHardwareTap? {
        var t: AudioObjectID = 0
        try _caCheck(AudioHardwareCreateProcessTap(description, &t))
        return t == 0 ? nil : AudioHardwareTap(id: t)
    }
    open func destroyProcessTap(_ tap: AudioHardwareTap) throws { try _caCheck(AudioHardwareDestroyProcessTap(tap.id)) }

    open func device(forUID UID: String) throws -> AudioHardwareDevice? { _opDispositivo(try _traduz("uidd", UID)) }
    open func clock(forUID UID: String) throws -> AudioHardwareClock? { let i = try _traduz("uidc", UID); return i == 0 ? nil : AudioHardwareClock(id: i) }
    open func box(forUID UID: String) throws -> AudioHardwareBox? { let i = try _traduz("uidb", UID); return i == 0 ? nil : AudioHardwareBox(id: i) }
    open func tap(forUID UID: String) throws -> AudioHardwareTap? { let i = try _traduz("uidt", UID); return i == 0 ? nil : AudioHardwareTap(id: i) }
    open func plugin(forBundleID ID: String) throws -> AudioHardwarePlugin? { let i = try _traduz("bidp", ID); return i == 0 ? nil : AudioHardwarePlugin(id: i) }
    open func process(for PID: pid_t) throws -> AudioHardwareProcess? {
        var p = PID
        let i = try withUnsafeBytes(of: &p) { q in try _get(_end("id2p"), AudioObjectID(0), qualifier: q) }
        return i == 0 ? nil : AudioHardwareProcess(id: i)
    }

    override public init(id: AudioObjectID) { super.init(id: id) }

    private func _opDispositivo(_ i: AudioObjectID) -> AudioHardwareDevice? { i == 0 ? nil : _caDispositivo(i) }
}

// ---------------------------------------------------------------- AudioHardwareClock

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareClock: AudioHardwareObject, @unchecked Sendable {
    /// um dispositivo responde 'uid ' (kAudioDevicePropertyDeviceUID); um relógio puro, 'cuid'
    open var uid: String {
        get throws { hasProperty(address: _end("uid ")) ? try _str("uid ") : try _str("cuid") }
    }
    open var transportType: UInt32 { get throws { try _u32("tran") } }
    open var clockDomain: UInt32 { get throws { try _u32("clkd") } }
    open var isAlive: Bool { get throws { try _bool("livn") } }
    open var isRunning: Bool { get throws { try _bool("goin") } }
    open var inputLatency: Int { get throws { Int(try _u32("ltnc", _ca.input)) } }
    open var outputLatency: Int { get throws { Int(try _u32("ltnc", _ca.output)) } }
    open var controls: [AudioHardwareControl] { get throws { try _ids("ctrl").map { AudioHardwareControl(id: $0) } } }
    open var nominalSampleRate: Double { get throws { try _f64("nsrt") } }
    open var availableNominalSampleRates: [AudioValueRange] {
        get throws { try _arr(_end("nsr#"), AudioValueRange(mMinimum: 0, mMaximum: 0)) }
    }
    open func setNominalSampleRate(_ sampleRate: Double) throws { try _set("nsrt", sampleRate) }

    override public init(id: AudioObjectID) { super.init(id: id) }
}

// ---------------------------------------------------------------- AudioHardwareDevice

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareDevice: AudioHardwareClock, @unchecked Sendable {
    open var configurationApplication: String { get throws { try _str("capp") } }
    open var modelUID: String { get throws { try _str("muid") } }
    open var relatedDevices: [AudioHardwareDevice] { get throws { try _ids("akin").map(_caDispositivo) } }
    open var canBeDefaultInputDevice: Bool { get throws { try _bool("dflt", _ca.input) } }
    open var canBeDefaultOutputDevice: Bool { get throws { try _bool("dflt", _ca.output) } }
    open var canBeDefaultSoundEffectsDevice: Bool { get throws { try _bool("sflt", _ca.output) } }
    open var streams: [AudioHardwareStream] { get throws { try _ids("stm#").map { AudioHardwareStream(id: $0) } } }
    open var inputSafetyOffset: Int { get throws { Int(try _u32("saft", _ca.input)) } }
    open var outputSafetyOffset: Int { get throws { Int(try _u32("saft", _ca.output)) } }
    open var icon: URL? { get throws { (try _objeto(_end("icon")) as? NSURL).map { URL._unconditionallyBridgeFromObjectiveC($0) } } }
    open var isHidden: Bool { get throws { try _bool("hidn") } }
    open var preferredInputChannelsForStereo: [UInt32] { get throws { try _arr(_end("dch2", _ca.input), UInt32(0)) } }
    open var preferredOutputChannelsForStereo: [UInt32] { get throws { try _arr(_end("dch2", _ca.output), UInt32(0)) } }
    open var isRunningInAProcess: Bool { get throws { try _bool("gone") } }
    open var hogModePID: pid_t { get throws { try _get(_end("oink"), pid_t(-1)) } }
    open var bufferFrameSize: Int { get throws { Int(try _u32("fsiz")) } }
    open var bufferFrameSizeRange: AudioValueRange { get throws { try _get(_end("fsz#"), AudioValueRange(mMinimum: 0, mMaximum: 0)) } }
    /// kAudioDevicePropertyUsesVariableBufferFrameSizes: o maior tamanho; 0 quando o tamanho é fixo
    open var usesVariableBufferFrameSizes: Bool { get throws { try _u32("vfsz") != 0 } }
    open var largestVariableBufferFrameSize: Int { get throws { Int(try _u32("vfsz")) } }
    open var ioCycleUsage: Float { get throws { try _f32("ncyc") } }
    open var inputStreamConfiguration: [AudioBuffer] { get throws { try _configuracao(_ca.input) } }
    open var outputStreamConfiguration: [AudioBuffer] { get throws { try _configuracao(_ca.output) } }
    open var actualSampleRate: Double { get throws { try _f64("asrt") } }
    /// kAudioDevicePropertyClockDevice: o UID do relógio que dirige o dispositivo
    open var clock: AudioHardwareClock {
        get throws {
            let u = try _str("apcd")
            let i = try AudioHardwareSystem.shared._traduz("uidc", u)
            if i != 0 { return AudioHardwareClock(id: i) }
            let d = try AudioHardwareSystem.shared._traduz("uidd", u)
            if d != 0 { return _caRelogio(d) }
            throw AudioHardwareError(Int32(bitPattern: _ca.eBadObject))
        }
    }
    open var workgroup: WorkGroup {
        get throws {
            guard let w = try _objeto(_end("oswg")) as? WorkGroup else {
                throw AudioHardwareError(Int32(bitPattern: _ca.eUnknownProperty))
            }
            return w
        }
    }
    open var isProcessInputMuted: Bool { get throws { try _bool("appm", _ca.input) } }
    open var isProcessOutputMuted: Bool { get throws { try _bool("appm", _ca.output) } }
    open var currentTime: AudioTimeStamp {
        get throws {
            var t = AudioTimeStamp()
            try _caCheck(AudioDeviceGetCurrentTime(id, &t))
            return t
        }
    }

    open func setPreferredInputChannelsForStereo(_ channels: [UInt32]) throws { try _setPar(channels, _ca.input) }
    open func setPreferredOutputChannelsForStereo(_ channels: [UInt32]) throws { try _setPar(channels, _ca.output) }
    open func setBufferFrameSize(_ size: Int) throws { try _set("fsiz", UInt32(truncatingIfNeeded: size)) }
    open func setIOCycleUsage(_ usage: Float) throws { try _set("ncyc", usage) }
    open func setClock(_ clock: AudioHardwareClock) throws { try _setStr("apcd", try clock.uid) }
    open func setIsProcessInputMuted(_ muted: Bool) throws { try _set("appm", UInt32(muted ? 1 : 0), _ca.input) }
    open func setIsProcessOutputMuted(_ muted: Bool) throws { try _set("appm", UInt32(muted ? 1 : 0), _ca.output) }
    /// escreve o pid deste processo em kAudioDevicePropertyHogMode (o HAL alterna) e devolve o dono que ficou
    open func toggleHogMode() throws -> pid_t {
        try _set("oink", getpid())
        return try hogModePID
    }
    open func translateTime(_ timestamp: AudioTimeStamp) throws -> AudioTimeStamp {
        var i = timestamp
        var o = AudioTimeStamp()
        o.mFlags = timestamp.mFlags
        try _caCheck(AudioDeviceTranslateTime(id, &i, &o))
        return o
    }
    open func nearestStartTime(atTime timestamp: AudioTimeStamp, withFlags flags: UInt32 = 0) throws -> AudioTimeStamp {
        var t = timestamp
        try _caCheck(AudioDeviceGetNearestStartTime(id, &t, flags))
        return t
    }
    open func start(IOProcID: AudioDeviceIOProcID? = nil) throws { try _caCheck(AudioDeviceStart(id, IOProcID)) }
    open func start(at time: AudioTimeStamp, flags: UInt32 = 0, IOProcID: AudioDeviceIOProcID? = nil) throws -> AudioTimeStamp? {
        var t = time
        try _caCheck(AudioDeviceStartAtTime(id, IOProcID, &t, flags))
        return t
    }
    open func stop(IOProcID: AudioDeviceIOProcID? = nil) throws { try _caCheck(AudioDeviceStop(id, IOProcID)) }

    override public init(id: AudioObjectID) { super.init(id: id) }

    /// kAudioDevicePropertyStreamConfiguration: um AudioBufferList com um AudioBuffer por stream do escopo
    private func _configuracao(_ escopo: UInt32) throws -> [AudioBuffer] {
        var a = _end("slay", escopo)
        var n: UInt32 = 0
        try _caCheck(AudioObjectGetPropertyDataSize(id, &a, 0, nil, &n))
        let tam = max(Int(n), AudioBufferList.sizeInBytes(maximumBuffers: 1))
        let p = UnsafeMutableRawPointer.allocate(byteCount: tam, alignment: 16)
        defer { p.deallocate() }
        p.initializeMemory(as: UInt8.self, repeating: 0, count: tam)
        var sz = UInt32(tam)
        try _caCheck(AudioObjectGetPropertyData(id, &a, 0, nil, &sz, p))
        let l = UnsafeMutableAudioBufferListPointer(p.assumingMemoryBound(to: AudioBufferList.self))
        return Array(l)
    }
    private func _setPar(_ c: [UInt32], _ escopo: UInt32) throws {
        guard c.count == 2 else { throw AudioHardwareError(Int32(bitPattern: _ca.eBadPropertySize)) }
        try _set(_end("dch2", escopo), (c[0], c[1]))
    }
}

// ---------------------------------------------------------------- AudioHardwareAggregateDevice

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareAggregateDevice: AudioHardwareDevice, @unchecked Sendable {
    /// kAudioAggregateDevicePropertyFullSubDeviceList: CFArray com os UIDs de todos os subdispositivos
    open var subdevices: [AudioHardwareClock] {
        get throws { try _uids("grup").compactMap { try _porUID($0) } }
    }
    open var activeSubdevices: [AudioHardwareClock] { get throws { try _ids("agrp").map(_caRelogio) } }
    /// kAudioAggregateDevicePropertyTapList: CFArray com os UIDs dos taps
    open var subtaps: [AudioHardwareTap] {
        get throws { try _uids("tap#").compactMap { try AudioHardwareSystem.shared.tap(forUID: $0) } }
    }
    open var activeSubtaps: [AudioHardwareTap] { get throws { try _ids("atap").map { AudioHardwareTap(id: $0) } } }
    open var clockSource: AudioHardwareObject? {
        get throws {
            let u = try _str("apcd")
            return u.isEmpty ? nil : try _porUID(u)
        }
    }
    open var composition: [String: Any] {
        get throws { (try _objeto(_end("acom")) as? NSDictionary).map { [String: Any]._unconditionallyBridgeFromObjectiveC($0) } ?? [:] }
    }

    open func setSubdevices(_ devices: [AudioHardwareClock]) throws {
        try _setObjeto(_end("grup"), try devices.map { try $0.uid._bridgeToObjectiveC() }._bridgeToObjectiveC())
    }
    open func setSubtaps(_ taps: [AudioHardwareTap]) throws {
        try _setObjeto(_end("tap#"), try taps.map { try $0.uid._bridgeToObjectiveC() }._bridgeToObjectiveC())
    }
    open func setClockSource(_ object: AudioHardwareObject) throws {
        let u: String
        if let c = object as? AudioHardwareClock { u = try c.uid } else { u = try object._str("uid ") }
        try _setStr("apcd", u)
    }
    open func setComposition(_ composition: [String: Any]) throws { try _setObjeto(_end("acom"), composition._bridgeToObjectiveC()) }

    override public init(id: AudioObjectID) { super.init(id: id) }

    private func _uids(_ s: StaticString) throws -> [String] {
        guard let a = try _objeto(_end(s)) as? NSArray else { return [] }
        return (0..<a.count).compactMap { (a.object(at: $0) as? NSString).map(_caSw) }
    }
    private func _porUID(_ u: String) throws -> AudioHardwareClock? {
        let s = AudioHardwareSystem.shared
        if let d = try s.device(forUID: u) { return d }
        return try s.clock(forUID: u)
    }
}

// ---------------------------------------------------------------- AudioHardwareStream

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareStream: AudioHardwareObject, @unchecked Sendable {
    open var isActive: Bool { get throws { try _bool("sact") } }
    open var direction: AudioHardwareDirection { get throws { AudioHardwareDirection(rawValue: try _u32("sdir")) ?? .output } }
    open var terminalType: UInt32 { get throws { try _u32("term") } }
    open var startingChannel: Int { get throws { Int(try _u32("schn")) } }
    open var latency: Int { get throws { Int(try _u32("ltnc")) } }
    open var virtualFormat: AudioStreamBasicDescription { get throws { try _get(_end("sfmt"), AudioStreamBasicDescription()) } }
    open var availableVirtualFormats: [AudioStreamRangedDescription] { get throws { try _arr(_end("sfma"), AudioStreamRangedDescription()) } }
    open var physicalFormat: AudioStreamBasicDescription { get throws { try _get(_end("pft "), AudioStreamBasicDescription()) } }
    open var availablePhysicalFormats: [AudioStreamRangedDescription] { get throws { try _arr(_end("pfta"), AudioStreamRangedDescription()) } }

    open func setIsActive(_ active: Bool) throws { try _set("sact", UInt32(active ? 1 : 0)) }
    open func setVirtualFormat(_ format: AudioStreamBasicDescription) throws { try _set("sfmt", format) }
    open func setPhysicalFormat(_ format: AudioStreamBasicDescription) throws { try _set("pft ", format) }

    override public init(id: AudioObjectID) { super.init(id: id) }
}

// ---------------------------------------------------------------- AudioHardwareControl

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareControl: AudioHardwareObject, @unchecked Sendable {
    @available(macOS 27.0, *)
    open var scope: AudioObjectPropertyScope { get throws { try _u32("cscp") } }
    @available(macOS 27.0, *)
    open var element: AudioObjectPropertyElement { get throws { try _u32("celm") } }
    open var sliderValue: UInt32 { get throws { try _u32("sdrv") } }
    open var sliderRange: [UInt32] { get throws { try _arr(_end("sdrr"), UInt32(0)) } }
    open var volumeScalarValue: Float { get throws { try _f32("lcsv") } }
    open var volumeDecibelValue: Float { get throws { try _f32("lcdv") } }
    open var volumeDecibelRange: AudioValueRange { get throws { try _get(_end("lcdr"), AudioValueRange(mMinimum: 0, mMaximum: 0)) } }
    open var booleanValue: Bool { get throws { try _bool("bcvl") } }
    open var selectedItems: [UInt32] { get throws { try _arr(_end("scci"), UInt32(0)) } }
    open var availableItems: [UInt32] { get throws { try _arr(_end("scai"), UInt32(0)) } }
    open var stereoPanValue: Float { get throws { try _f32("spcv") } }
    open var stereoPanChannels: [UInt32] { get throws { try _arr(_end("spcc"), UInt32(0)) } }

    open func setSliderValue(_ value: UInt32) throws { try _set("sdrv", value) }
    open func setVolumeScalarValue(_ value: Float) throws { try _set("lcsv", value) }
    open func setVolumeDecibelValue(_ value: Float) throws { try _set("lcdv", value) }
    open func setBooleanValue(_ value: Bool) throws { try _set("bcvl", UInt32(value ? 1 : 0)) }
    open func setSelectedItems(_ items: [UInt32]) throws {
        var a = _end("scci")
        try items.withUnsafeBytes { b in
            var um: UInt32 = 0
            try _caCheck(b.count == 0 ? AudioObjectSetPropertyData(id, &a, 0, nil, 0, &um)
                                      : AudioObjectSetPropertyData(id, &a, 0, nil, UInt32(b.count), b.baseAddress!))
        }
    }
    open func setStereoPanValue(_ value: Float) throws { try _set("spcv", value) }
    /// kAudioLevelControlPropertyConvertScalarToDecibels: o valor vai e volta no próprio dado da propriedade
    open func convertToDecibels(fromScalar scalar: Float) throws -> Float { try _get(_end("lcsd"), scalar) }
    open func convertToScalar(fromDecibels decibels: Float) throws -> Float { try _get(_end("lcds"), decibels) }
    open func selectorItemName(fromID ID: UInt32) throws -> String {
        var i = ID
        let o = try withUnsafeBytes(of: &i) { q in try _objeto(_end("scin"), qualifier: q) }
        return (o as? NSString).map(_caSw) ?? ""
    }
    open func selectorItemKind(fromID ID: UInt32) throws -> UInt32 {
        var i = ID
        return try withUnsafeBytes(of: &i) { q in try _get(_end("clkk"), UInt32(0), qualifier: q) }
    }

    override public init(id: AudioObjectID) { super.init(id: id) }
}

// ---------------------------------------------------------------- AudioHardwareBox

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareBox: AudioHardwareObject, @unchecked Sendable {
    open var uid: String { get throws { try _str("buid") } }
    open var transportType: UInt32 { get throws { try _u32("tran") } }
    open var hasAudio: Bool { get throws { try _bool("bhau") } }
    open var hasVideo: Bool { get throws { try _bool("bhvi") } }
    open var hasMIDI: Bool { get throws { try _bool("bhmi") } }
    open var isProtected: Bool { get throws { try _bool("bpro") } }
    open var enabled: Bool { get throws { try _bool("bxon") } }
    open var devices: [AudioHardwareDevice] { get throws { try _ids("bdv#").map(_caDispositivo) } }
    open var clocks: [AudioHardwareClock] { get throws { try _ids("bcl#").map { AudioHardwareClock(id: $0) } } }
    open func enable() throws { try _set("bxon", UInt32(1)) }
    open func disable() throws { try _set("bxon", UInt32(0)) }

    override public init(id: AudioObjectID) { super.init(id: id) }
}

// ---------------------------------------------------------------- AudioHardwarePlugin

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwarePlugin: AudioHardwareObject, @unchecked Sendable {
    open var bundleID: String { get throws { try _str("piid") } }
    open var devices: [AudioHardwareDevice] { get throws { try _ids("dev#").map(_caDispositivo) } }
    open var boxes: [AudioHardwareBox] { get throws { try _ids("box#").map { AudioHardwareBox(id: $0) } } }
    open var clocks: [AudioHardwareClock] { get throws { try _ids("clk#").map { AudioHardwareClock(id: $0) } } }
    open func device(forUID UID: String) throws -> AudioHardwareDevice? { let i = try _traduz("uidd", UID); return i == 0 ? nil : _caDispositivo(i) }
    open func box(forUID UID: String) throws -> AudioHardwareBox? { let i = try _traduz("uidb", UID); return i == 0 ? nil : AudioHardwareBox(id: i) }
    open func clock(forUID UID: String) throws -> AudioHardwareClock? { let i = try _traduz("uidc", UID); return i == 0 ? nil : AudioHardwareClock(id: i) }

    override public init(id: AudioObjectID) { super.init(id: id) }
}

// ---------------------------------------------------------------- AudioHardwareProcess

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareProcess: AudioHardwareObject, @unchecked Sendable {
    open var pid: pid_t { get throws { try _get(_end("ppid"), pid_t(-1)) } }
    open var bundleID: String? {
        get throws { (try _objeto(_end("pbid")) as? NSString).map(_caSw) }
    }
    open var devices: [AudioHardwareDevice] { get throws { try _ids("pdv#").map(_caDispositivo) } }
    open var isRunning: Bool { get throws { try _bool("pir?") } }
    open var isRunningInput: Bool { get throws { try _bool("piri") } }
    open var isRunningOutput: Bool { get throws { try _bool("piro") } }

    override public init(id: AudioObjectID) { super.init(id: id) }
}

// ---------------------------------------------------------------- AudioHardwareTap

@_inheritsConvenienceInitializers
@available(macOS 15.0, *)
open class AudioHardwareTap: AudioHardwareObject, @unchecked Sendable {
    open var uid: String { get throws { try _str("tuid") } }
    open var description: CATapDescription {
        get throws {
            guard let d = try _objeto(_end("tdsc")) as? CATapDescription else {
                throw AudioHardwareError(Int32(bitPattern: _ca.eUnknownProperty))
            }
            return d
        }
    }
    open var format: AudioStreamBasicDescription { get throws { try _get(_end("tfmt"), AudioStreamBasicDescription()) } }
    open func setDescription(_ description: CATapDescription) throws { try _setObjeto(_end("tdsc"), description) }

    override public init(id: AudioObjectID) { super.init(id: id) }
}
