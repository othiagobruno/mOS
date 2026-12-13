// mOS — overlay Swift do CoreAudio (/usr/lib/swift/libswiftCoreAudio.dylib; tools/build-swift-overlays-sdk.sh).
// Assinaturas do overlay da Apple, para os nomes mangled ($s9CoreAudio013UnsafeMutableB17BufferListPointerV...) saírem
// iguais. Tudo aqui é aritmética de ponteiro sobre o layout de AudioBufferList (CoreAudio_mos.h): não há chamada ao
// libSystem além de calloc. Por enquanto: AudioBufferList, AudioBuffer e UnsafeMutableAudioBufferListPointer. As
// classes AudioHardware* (macOS 15+) e AudioChannelLayout ainda não.
@_exported import CoreAudio
import Darwin

// ---------------------------------------------------------------- AudioBuffer <-> UnsafeBufferPointer

extension UnsafeBufferPointer {
    public init(_ audioBuffer: AudioBuffer) {
        let n = Int(audioBuffer.mDataByteSize) / MemoryLayout<Element>.stride
        self.init(start: audioBuffer.mData.map { UnsafePointer($0.assumingMemoryBound(to: Element.self)) }, count: n)
    }
}

extension UnsafeMutableBufferPointer {
    public init(_ audioBuffer: AudioBuffer) {
        let n = Int(audioBuffer.mDataByteSize) / MemoryLayout<Element>.stride
        self.init(start: audioBuffer.mData.map { $0.assumingMemoryBound(to: Element.self) }, count: n)
    }
}

extension AudioBuffer {
    public init<Element>(_ typedBuffer: UnsafeMutableBufferPointer<Element>, numberOfChannels: Int) {
        self.init()
        mNumberChannels = UInt32(numberOfChannels)
        mData = UnsafeMutableRawPointer(typedBuffer.baseAddress)
        mDataByteSize = UInt32(typedBuffer.count * MemoryLayout<Element>.stride)
    }
}

// ---------------------------------------------------------------- AudioBufferList

/// deslocamento de mBuffers[0] dentro de AudioBufferList (8 em x86_64 e arm64: o UInt32 mais o alinhamento do ponteiro)
@inline(__always) internal var _mosBuffersOffset: Int { MemoryLayout<AudioBufferList>.offset(of: \AudioBufferList.mBuffers)! }

extension AudioBufferList {
    /// bytes de um AudioBufferList com espaço para `maximumBuffers` AudioBuffer (o 1º já faz parte da struct)
    public static func sizeInBytes(maximumBuffers: Int) -> Int {
        precondition(maximumBuffers >= 1, "AudioBufferList precisa de pelo menos um AudioBuffer")
        return _mosBuffersOffset + maximumBuffers * MemoryLayout<AudioBuffer>.stride
    }

    /// como no macOS: memória do calloc, zerada, com mNumberBuffers = maximumBuffers; quem chama libera com free()
    public static func allocate(maximumBuffers: Int) -> UnsafeMutableAudioBufferListPointer {
        let size = sizeInBytes(maximumBuffers: maximumBuffers)
        guard let raw = calloc(size, 1) else { fatalError("AudioBufferList.allocate: sem memória para \(size) bytes") }
        let abl = raw.bindMemory(to: AudioBufferList.self, capacity: 1)
        abl.pointee.mNumberBuffers = UInt32(maximumBuffers)
        return UnsafeMutableAudioBufferListPointer(abl)
    }
}

// ---------------------------------------------------------------- UnsafeMutableAudioBufferListPointer

public struct UnsafeMutableAudioBufferListPointer {
    public init(_ p: UnsafeMutablePointer<AudioBufferList>) {
        unsafeMutablePointer = p
    }

    public init?(_ p: UnsafeMutablePointer<AudioBufferList>?) {
        guard let p = p else { return nil }
        self.init(p)
    }

    /// mNumberBuffers do AudioBufferList apontado
    public var count: Int {
        get { Int(unsafeMutablePointer.pointee.mNumberBuffers) }
        nonmutating set(newValue) { unsafeMutablePointer.pointee.mNumberBuffers = UInt32(newValue) }
    }

    public var unsafePointer: UnsafePointer<AudioBufferList> { UnsafePointer(unsafeMutablePointer) }

    public var unsafeMutablePointer: UnsafeMutablePointer<AudioBufferList>

    /// &mBuffers[0]: o vetor de tamanho variável que segue mNumberBuffers
    internal var _buffers: UnsafeMutablePointer<AudioBuffer> {
        (UnsafeMutableRawPointer(unsafeMutablePointer) + _mosBuffersOffset).assumingMemoryBound(to: AudioBuffer.self)
    }
}

extension UnsafeMutableAudioBufferListPointer: MutableCollection, RandomAccessCollection {
    public typealias Element = AudioBuffer
    public typealias Index = Int
    public typealias Indices = Range<Int>

    public var startIndex: Int { 0 }
    public var endIndex: Int { count }

    public subscript(index: Index) -> Element {
        _read {
            precondition(index >= 0 && index < count, "índice fora do AudioBufferList")
            yield _buffers[index]
        }
        nonmutating _modify {
            precondition(index >= 0 && index < count, "índice fora do AudioBufferList")
            yield &_buffers[index]
        }
    }

    public typealias Iterator = IndexingIterator<UnsafeMutableAudioBufferListPointer>
    public typealias SubSequence = Slice<UnsafeMutableAudioBufferListPointer>
}
