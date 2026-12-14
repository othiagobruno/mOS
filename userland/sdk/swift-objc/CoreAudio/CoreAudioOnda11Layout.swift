// mOS — onda 11: AudioChannelLayout no overlay Swift do CoreAudio (sizeInBytes/allocate, os ponteiros
// AudioChannelLayout.UnsafePointer e .UnsafeMutablePointer, ManagedAudioChannelLayout) e a extensão Swift do
// CATapDescription. Aritmética sobre o layout do CoreAudioTypes (12 bytes de cabeçalho, 20 por descrição).
// Medido no macOS 27.2 (14 dez. 2026): sizeInBytes(maximumDescriptions: n) = 12 + 20n; ManagedAudioChannelLayout(tag:)
// guarda uma descrição com o rótulo kAudioChannelLabel_Unknown; numberOfChannels é o número de descrições com a tag
// UseChannelDescriptions, os bits do bitmap com UseChannelBitmap e tag & 0xFFFF nas outras; maximumDescriptions 0 e
// channelDescriptions vazio param o processo; == compara tag, bitmap e cada descrição (rótulo, flags e coordenadas).
import Foundation

internal let _acdCabecalho = 12                                       // tag, bitmap, mNumberChannelDescriptions
internal let _acdPasso = MemoryLayout<AudioChannelDescription>.stride // 20
internal let _acdRotuloDesconhecido: AudioChannelLabel = 0xFFFF_FFFF  // kAudioChannelLabel_Unknown
internal let _acdTagDescricoes: AudioChannelLayoutTag = 0              // kAudioChannelLayoutTag_UseChannelDescriptions
internal let _acdTagBitmap: AudioChannelLayoutTag = 1 << 16            // kAudioChannelLayoutTag_UseChannelBitmap

@inline(__always)
internal func _acdDescricoes(_ p: Swift.UnsafeMutablePointer<AudioChannelLayout>) -> Swift.UnsafeMutablePointer<AudioChannelDescription> {
    (UnsafeMutableRawPointer(p) + _acdCabecalho).assumingMemoryBound(to: AudioChannelDescription.self)
}

extension AudioChannelLayout {
    @available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
    public static func sizeInBytes(maximumDescriptions: Int) -> Int {
        precondition(maximumDescriptions >= 1, "AudioChannelLayout precisa de pelo menos uma AudioChannelDescription")
        return _acdCabecalho + maximumDescriptions * _acdPasso
    }

    /// memória do calloc, zerada, com mNumberChannelDescriptions = maximumDescriptions; quem chama libera com free()
    @available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
    public static func allocate(maximumDescriptions: Int) -> AudioChannelLayout.UnsafeMutablePointer {
        let n = sizeInBytes(maximumDescriptions: maximumDescriptions)
        guard let raw = calloc(n, 1) else { fatalError("AudioChannelLayout.allocate: sem memória para \(n) bytes") }
        let p = raw.bindMemory(to: AudioChannelLayout.self, capacity: 1)
        p.pointee.mNumberChannelDescriptions = UInt32(maximumDescriptions)
        return AudioChannelLayout.UnsafeMutablePointer(p)
    }
}

extension AudioChannelLayout {
    @available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
    public struct UnsafeMutablePointer {
        public init(_ p: Swift.UnsafeMutablePointer<AudioChannelLayout>) { unsafeMutablePointer = p }

        public init?(_ p: Swift.UnsafeMutablePointer<AudioChannelLayout>?) {
            guard let p else { return nil }
            unsafeMutablePointer = p
        }

        public var count: Int {
            get { Int(unsafeMutablePointer.pointee.mNumberChannelDescriptions) }
            nonmutating set(newValue) { unsafeMutablePointer.pointee.mNumberChannelDescriptions = UInt32(newValue) }
        }

        public var unsafePointer: Swift.UnsafePointer<AudioChannelLayout> { Swift.UnsafePointer(unsafeMutablePointer) }

        public var unsafeMutablePointer: Swift.UnsafeMutablePointer<AudioChannelLayout>
    }
}

@available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
extension AudioChannelLayout.UnsafeMutablePointer: MutableCollection, RandomAccessCollection {
    public typealias Element = AudioChannelDescription
    public typealias Index = Int
    public typealias Indices = Range<Int>

    public var startIndex: Int { 0 }
    public var endIndex: Int { count }

    public subscript(index: Index) -> Element {
        _read {
            precondition(index >= 0 && index < count, "índice fora do AudioChannelLayout")
            yield _acdDescricoes(unsafeMutablePointer)[index]
        }
        nonmutating _modify {
            precondition(index >= 0 && index < count, "índice fora do AudioChannelLayout")
            yield &_acdDescricoes(unsafeMutablePointer)[index]
        }
    }

    public typealias Iterator = IndexingIterator<AudioChannelLayout.UnsafeMutablePointer>
    public typealias SubSequence = Slice<AudioChannelLayout.UnsafeMutablePointer>
}

extension AudioChannelLayout {
    @available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
    public struct UnsafePointer {
        public init(_ p: Swift.UnsafePointer<AudioChannelLayout>) { unsafePointer = p }

        public init?(_ p: Swift.UnsafePointer<AudioChannelLayout>?) {
            guard let p else { return nil }
            unsafePointer = p
        }

        public var count: Int { Int(unsafePointer.pointee.mNumberChannelDescriptions) }

        public var unsafePointer: Swift.UnsafePointer<AudioChannelLayout>
    }
}

@available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
extension AudioChannelLayout.UnsafePointer: Collection, RandomAccessCollection {
    public typealias Element = AudioChannelDescription
    public typealias Index = Int
    public typealias Indices = Range<Int>

    public var startIndex: Int { 0 }
    public var endIndex: Int { count }

    public subscript(index: Index) -> Element {
        _read {
            precondition(index >= 0 && index < count, "índice fora do AudioChannelLayout")
            yield _acdDescricoes(Swift.UnsafeMutablePointer(mutating: unsafePointer))[index]
        }
    }

    public typealias Iterator = IndexingIterator<AudioChannelLayout.UnsafePointer>
    public typealias SubSequence = Slice<AudioChannelLayout.UnsafePointer>
}

extension AudioChannelDescription {
    @available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
    public static func == (lhs: AudioChannelDescription, rhs: AudioChannelDescription) -> Bool {
        lhs.mChannelLabel == rhs.mChannelLabel && lhs.mChannelFlags == rhs.mChannelFlags &&
            lhs.mCoordinates.0 == rhs.mCoordinates.0 && lhs.mCoordinates.1 == rhs.mCoordinates.1 &&
            lhs.mCoordinates.2 == rhs.mCoordinates.2
    }
}

// ---------------------------------------------------------------- ManagedAudioChannelLayout

/// a memória do layout com o desalocador do dono (copy-on-write pela ManagedAudioChannelLayout)
internal final class _ACLArmazem {
    let ponteiro: AudioChannelLayout.UnsafePointer
    let desaloca: (AudioChannelLayout.UnsafePointer) -> Void
    init(_ p: AudioChannelLayout.UnsafePointer, _ d: @escaping (AudioChannelLayout.UnsafePointer) -> Void) {
        ponteiro = p
        desaloca = d
    }
    var mutavel: Swift.UnsafeMutablePointer<AudioChannelLayout> { Swift.UnsafeMutablePointer(mutating: ponteiro.unsafePointer) }
    deinit { desaloca(ponteiro) }

    /// cópia em memória do malloc (12 + 20n bytes, n >= 1)
    static func novo(descricoes n: Int) -> _ACLArmazem {
        let m = AudioChannelLayout.allocate(maximumDescriptions: n)
        return _ACLArmazem(AudioChannelLayout.UnsafePointer(m.unsafePointer)) { free(Swift.UnsafeMutableRawPointer(mutating: $0.unsafePointer)) }
    }
    func copia() -> _ACLArmazem {
        let n = max(Int(ponteiro.unsafePointer.pointee.mNumberChannelDescriptions), 1)
        let c = _ACLArmazem.novo(descricoes: n)
        memcpy(c.mutavel, ponteiro.unsafePointer, AudioChannelLayout.sizeInBytes(maximumDescriptions: n))
        return c
    }
}

@available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
public struct ManagedAudioChannelLayout {
    internal var _a: _ACLArmazem

    public init(audioChannelLayoutPointer: AudioChannelLayout.UnsafePointer,
                deallocator: @escaping (AudioChannelLayout.UnsafePointer) -> Void) {
        _a = _ACLArmazem(audioChannelLayoutPointer, deallocator)
    }

    public init(tag: AudioChannelLayoutTag) {
        self.init(maximumDescriptions: 1)
        _a.mutavel.pointee.mChannelLayoutTag = tag
        setAllToUnknown()
    }

    public init(maximumDescriptions: Int) {
        _a = _ACLArmazem.novo(descricoes: maximumDescriptions)
    }

    public init(channelDescriptions: [AudioChannelDescription]) {
        self.init(maximumDescriptions: channelDescriptions.count)
        let d = _acdDescricoes(_a.mutavel)
        for (i, c) in channelDescriptions.enumerated() { d[i] = c }
    }

    private mutating func _unico() {
        if !isKnownUniquelyReferenced(&_a) { _a = _a.copia() }
    }

    public var tag: AudioChannelLayoutTag {
        get { _a.ponteiro.unsafePointer.pointee.mChannelLayoutTag }
        set(newValue) { _unico(); _a.mutavel.pointee.mChannelLayoutTag = newValue }
    }

    public var bitmap: AudioChannelBitmap {
        get { _a.ponteiro.unsafePointer.pointee.mChannelBitmap }
        set(newValue) { _unico(); _a.mutavel.pointee.mChannelBitmap = newValue }
    }

    /// cada descrição vira kAudioChannelLabel_Unknown, sem flags nem coordenadas
    public mutating func setAllToUnknown() {
        _unico()
        let d = _acdDescricoes(_a.mutavel)
        for i in 0..<Int(_a.mutavel.pointee.mNumberChannelDescriptions) {
            d[i] = AudioChannelDescription(mChannelLabel: _acdRotuloDesconhecido, mChannelFlags: [], mCoordinates: (0, 0, 0))
        }
    }

    public var channelDescriptions: ChannelDescriptions {
        _read { yield ChannelDescriptions(_lista: Array(_a.ponteiro)) }
        _modify {
            var c = ChannelDescriptions(_lista: Array(_a.ponteiro))
            defer {
                _unico()
                let n = min(c._lista.count, Int(_a.mutavel.pointee.mNumberChannelDescriptions))
                let d = _acdDescricoes(_a.mutavel)
                for i in 0..<n { d[i] = c._lista[i] }
            }
            yield &c
        }
    }

    public var sizeInBytes: Int {
        AudioChannelLayout.sizeInBytes(maximumDescriptions: max(Int(_a.ponteiro.unsafePointer.pointee.mNumberChannelDescriptions), 1))
    }

    public var numberOfChannels: Int {
        let l = _a.ponteiro.unsafePointer.pointee
        switch l.mChannelLayoutTag {
        case _acdTagDescricoes: return Int(l.mNumberChannelDescriptions)
        case _acdTagBitmap: return l.mChannelBitmap.rawValue.nonzeroBitCount
        default: return Int(l.mChannelLayoutTag & 0xFFFF)
        }
    }

    public func withUnsafePointer<Result>(_ body: (Swift.UnsafePointer<AudioChannelLayout>) throws -> Result) rethrows -> Result {
        try withExtendedLifetime(_a) { try body(_a.ponteiro.unsafePointer) }
    }

    public mutating func withUnsafeMutablePointer<Result>(_ body: (Swift.UnsafeMutablePointer<AudioChannelLayout>) throws -> Result) rethrows -> Result {
        _unico()
        return try withExtendedLifetime(_a) { try body(_a.mutavel) }
    }

    public struct ChannelDescriptions: MutableCollection, RandomAccessCollection {
        internal var _lista: [AudioChannelDescription]

        public typealias Element = AudioChannelDescription
        public typealias Index = Int
        public typealias Indices = Range<Int>

        public var startIndex: Int { 0 }
        public var endIndex: Int { _lista.count }
        public var count: Int { _lista.count }

        public subscript(index: Index) -> Element {
            _read { yield _lista[index] }
            _modify { yield &_lista[index] }
        }

        public typealias Iterator = IndexingIterator<ManagedAudioChannelLayout.ChannelDescriptions>
        public typealias SubSequence = Slice<ManagedAudioChannelLayout.ChannelDescriptions>
    }
}

@available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
extension ManagedAudioChannelLayout.ChannelDescriptions: Equatable {
    public static func == (lhs: ManagedAudioChannelLayout.ChannelDescriptions, rhs: ManagedAudioChannelLayout.ChannelDescriptions) -> Bool {
        lhs._lista.count == rhs._lista.count && zip(lhs._lista, rhs._lista).allSatisfy { $0 == $1 }
    }
}

@available(macOS 10.15, iOS 13.0, watchOS 6.0, tvOS 13.0, *)
extension ManagedAudioChannelLayout: Equatable {
    public static func == (lhs: ManagedAudioChannelLayout, rhs: ManagedAudioChannelLayout) -> Bool {
        lhs.tag == rhs.tag && lhs.bitmap == rhs.bitmap && lhs.channelDescriptions == rhs.channelDescriptions
    }
}

// ---------------------------------------------------------------- CATapDescription (a classe é do libSystem:
// coreaudio_onda11.c). Medido no macOS 27.2: o mixdown estéreo de [5] tem processes [5], stream nil, isMixdown true;
// o init por dispositivo guarda o stream e não é mixdown; os inits "Exclude"/"excluding" ligam isExclusive.

@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
extension CATapDescription {
    convenience public init(stereoMixdownOfProcesses processesIDsToIncludeInTap: [AudioObjectID]) {
        self.init(__stereoMixdownOfProcesses: processesIDsToIncludeInTap.map { NSNumber(value: $0) }._bridgeToObjectiveC())
    }
    convenience public init(monoMixdownOfProcesses processesIDsToIncludeInTap: [AudioObjectID]) {
        self.init(__monoMixdownOfProcesses: processesIDsToIncludeInTap.map { NSNumber(value: $0) }._bridgeToObjectiveC())
    }
    convenience public init(stereoGlobalTapButExcludeProcesses processesIDsToExcludeFromTap: [AudioObjectID]) {
        self.init(__stereoGlobalTapButExcludeProcesses: processesIDsToExcludeFromTap.map { NSNumber(value: $0) }._bridgeToObjectiveC())
    }
    convenience public init(monoGlobalTapButExcludeProcesses processesIDsToExcludeFromTap: [AudioObjectID]) {
        self.init(__monoGlobalTapButExcludeProcesses: processesIDsToExcludeFromTap.map { NSNumber(value: $0) }._bridgeToObjectiveC())
    }
    convenience public init(processes processesIDsToIncludeInTap: [AudioObjectID], deviceUID: String, stream: UInt) {
        self.init(__processes: processesIDsToIncludeInTap.map { NSNumber(value: $0) }._bridgeToObjectiveC(), andDeviceUID: deviceUID._bridgeToObjectiveC(),
                  withStream: Int(bitPattern: stream))
    }
    convenience public init(excludingProcesses processesIDsToExcludeFromTap: [AudioObjectID], deviceUID: String, stream: UInt) {
        self.init(__excludingProcesses: processesIDsToExcludeFromTap.map { NSNumber(value: $0) }._bridgeToObjectiveC(), andDeviceUID: deviceUID._bridgeToObjectiveC(),
                  withStream: Int(bitPattern: stream))
    }

    public var processes: [AudioObjectID] {
        get { let a = __processes; return (0..<a.count).compactMap { (a.object(at: $0) as? NSNumber)?.uint32Value } }
        set(processObjectIDs) { __processes = processObjectIDs.map { NSNumber(value: $0) }._bridgeToObjectiveC() }
    }

    public var stream: UInt? {
        get { __stream.map { $0.uintValue } }
        set(streamObject) { __stream = streamObject.map { NSNumber(value: $0) } }
    }
}
