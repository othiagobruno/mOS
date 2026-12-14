// mOS — AVFAudio (onda 9): a parte Swift do AVFAudio do macOS 27 que o mOS atende. AVReadOnlyAudioPCMBuffer (a cópia
// imutável e Sendable de um AVAudioPCMBuffer), os ChannelData/MutableChannelData com Span/MutableSpan sobre os planos,
// init(copying:), withUnsafeAudioBufferList, AVAudioFile.read(frameCount:)/write(from:), installAudioTap(...),
// scheduleBuffer(_:atTime:...) e AVAudioIONode.withAudioUnit. Assinaturas do AVFAudio.swiftinterface do SDK;
// implementação própria sobre o AVFAudio do libSystem (userland/libsystem/avfaudio.c).
//
// Fica de fora: o AVReadOnlyAudioCompressedBuffer e as extensões de Span do AVAudioCompressedBuffer (indisponíveis no
// macOS, e o AVAudioCompressedBuffer do libSystem não guarda pacotes); AVAudioSession.*Message, TagsDidChangeMessage e
// RegistrationsChangedMessage (pedem NotificationCenter.MainActorMessage/AsyncMessage, que o Foundation do mOS não tem);
// AVAudioNode.auAudioUnit/withAUAudioUnit, AVAudioUnit.audioUnit/withAudioUnit e AVAudioEngine.musicSequence (o
// libSystem não tem esses getters).
//
// O módulo compila com -enable-experimental-feature Lifetimes (os @_lifetime dos ChannelData), como o da Apple.

@_exported import AVFAudio
import Foundation
import CoreAudio

// ---------------------------------------------------------------- utilitários

internal func _avOSStatusError(_ code: Int, _ msg: String) -> NSError {
    let info: [String: Any] = ["NSLocalizedDescription": msg]
    return NSError(domain: "NSOSStatusErrorDomain"._bridgeToObjectiveC(), code: code, userInfo: info._bridgeToObjectiveC())
}

internal func _avSampleSize(_ f: AVAudioCommonFormat) -> Int {
    switch f {
    case .pcmFormatFloat32, .pcmFormatInt32: return 4
    case .pcmFormatFloat64: return 8
    case .pcmFormatInt16: return 2
    default: return 0
    }
}

internal func _avBytesPerFrame(_ f: AVAudioFormat) -> Int {
    _avSampleSize(f.commonFormat) * (f.isInterleaved ? Int(f.channelCount) : 1)
}

// os AudioBuffer de uma AudioBufferList (de tamanho variável: mBuffers[mNumberBuffers])
internal func _avBuffers(_ abl: UnsafePointer<AudioBufferList>) -> UnsafeBufferPointer<AudioBuffer> {
    let off = MemoryLayout<AudioBufferList>.offset(of: \AudioBufferList.mBuffers) ?? 8
    let base = (UnsafeRawPointer(abl) + off).assumingMemoryBound(to: AudioBuffer.self)
    return UnsafeBufferPointer(start: base, count: Int(abl.pointee.mNumberBuffers))
}

// copia os quadros válidos de src para dst (mesmo formato, dst com capacidade suficiente)
internal func _avCopyFrames(from src: AVAudioPCMBuffer, to dst: AVAudioPCMBuffer) {
    let n = min(src.frameLength, dst.frameCapacity)
    dst.frameLength = n
    let bytes = Int(n) * _avBytesPerFrame(src.format)
    let s = _avBuffers(src.audioBufferList), d = _avBuffers(UnsafePointer(dst.mutableAudioBufferList))
    for i in 0..<min(s.count, d.count) {
        if let sp = s[i].mData, let dp = d[i].mData, bytes > 0 { dp.copyMemory(from: sp, byteCount: bytes) }
    }
}

// quantos elementos o Span de um canal cobre: o plano inteiro (não intercalado) ou, intercalado, do primeiro
// elemento do canal até o fim dos quadros válidos (o elemento k * stride é o quadro k desse canal)
internal func _avChannelCount(_ b: AVAudioPCMBuffer, _ index: Int) -> Int {
    precondition(index >= 0 && index < Int(b.format.channelCount), "channelData: canal \(index) fora de 0..<\(b.format.channelCount)")
    let len = Int(b.frameLength)
    if b.format.isInterleaved { return len == 0 ? 0 : len * Int(b.stride) - index }
    return len
}

// ---------------------------------------------------------------- AVReadOnlyAudioPCMBuffer

public struct AVReadOnlyAudioPCMBuffer: @unchecked Sendable {
    internal let _buffer: AVAudioPCMBuffer

    public init(copying buffer: AVAudioPCMBuffer) {
        _buffer = AVAudioPCMBuffer(copying: buffer)
    }

    public init(unsafeRetaining buffer: sending AVAudioPCMBuffer) {
        _buffer = buffer
    }

    public init(format: AVAudioFormat, frameCapacity: Int, initializingWith: (_ audioBufferList: UnsafeMutablePointer<AudioBufferList>) throws -> Void) throws {
        guard frameCapacity > 0, frameCapacity <= Int(UInt32.max),
              let b = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: AVAudioFrameCount(frameCapacity)) else {
            throw _avOSStatusError(-50, "AVReadOnlyAudioPCMBuffer: formato ou capacidade inválidos")
        }
        // a lista aponta para os planos do buffer; o bloco escreve as amostras e o mDataByteSize do que escreveu
        b.frameLength = b.frameCapacity
        let abl = b.mutableAudioBufferList
        try initializingWith(abl)
        let bpf = _avBytesPerFrame(format)
        let first = _avBuffers(UnsafePointer(abl)).first
        let frames = bpf > 0 ? Int(first?.mDataByteSize ?? 0) / bpf : 0
        b.frameLength = AVAudioFrameCount(min(frames, frameCapacity))
        _buffer = b
    }

    public var format: AVAudioFormat { _buffer.format }

    public var frameCapacity: Int { Int(_buffer.frameCapacity) }

    public var frameLength: Int { Int(_buffer.frameLength) }

    public var stride: Int { Int(_buffer.stride) }

    public enum ChannelData: ~Escapable {
        case int16(Span<Int16>)
        case int32(Span<Int32>)
        case float(Span<Float>)
    }

    public func withUnsafeAudioBufferList<R>(_ body: (UnsafePointer<AudioBufferList>) throws -> R) rethrows -> R {
        try body(_buffer.audioBufferList)
    }

    @_lifetime(borrow self)
    public func channelData(_ index: Int) -> AVReadOnlyAudioPCMBuffer.ChannelData {
        let b = _buffer, n = _avChannelCount(b, index)
        switch b.format.commonFormat {
        case .pcmFormatFloat32:
            let s = Span<Float>(_unsafeStart: UnsafePointer(b.floatChannelData![index]), count: n)
            return .float(_overrideLifetime(s, borrowing: self))
        case .pcmFormatInt16:
            let s = Span<Int16>(_unsafeStart: UnsafePointer(b.int16ChannelData![index]), count: n)
            return .int16(_overrideLifetime(s, borrowing: self))
        case .pcmFormatInt32:
            let s = Span<Int32>(_unsafeStart: UnsafePointer(b.int32ChannelData![index]), count: n)
            return .int32(_overrideLifetime(s, borrowing: self))
        default:
            preconditionFailure("channelData: o formato \(b.format.commonFormat.rawValue) não é Int16, Int32 nem Float32")
        }
    }
}

// ---------------------------------------------------------------- AVAudioPCMBuffer

extension AVAudioPCMBuffer {
    public convenience init(copying readOnlyBuffer: AVReadOnlyAudioPCMBuffer) {
        self.init(copying: readOnlyBuffer._buffer)
    }

    public convenience init(copying source: AVAudioPCMBuffer) {
        self.init(pcmFormat: source.format, frameCapacity: max(source.frameCapacity, 1))!
        _avCopyFrames(from: source, to: self)
    }

    public enum ChannelData: ~Escapable {
        case int16(Span<Int16>)
        case int32(Span<Int32>)
        case float(Span<Float>)
    }

    public enum MutableChannelData: ~Copyable, ~Escapable {
        case int16(MutableSpan<Int16>)
        case int32(MutableSpan<Int32>)
        case float(MutableSpan<Float>)
    }

    public func withUnsafeAudioBufferList<R>(_ body: (UnsafePointer<AudioBufferList>) throws -> R) rethrows -> R {
        try body(audioBufferList)
    }

    @_lifetime(borrow self)
    public func channelData(_ index: Int) -> AVAudioPCMBuffer.ChannelData {
        let n = _avChannelCount(self, index)
        switch format.commonFormat {
        case .pcmFormatFloat32:
            let s = Span<Float>(_unsafeStart: UnsafePointer(floatChannelData![index]), count: n)
            return .float(_overrideLifetime(s, borrowing: self))
        case .pcmFormatInt16:
            let s = Span<Int16>(_unsafeStart: UnsafePointer(int16ChannelData![index]), count: n)
            return .int16(_overrideLifetime(s, borrowing: self))
        case .pcmFormatInt32:
            let s = Span<Int32>(_unsafeStart: UnsafePointer(int32ChannelData![index]), count: n)
            return .int32(_overrideLifetime(s, borrowing: self))
        default:
            preconditionFailure("channelData: o formato \(format.commonFormat.rawValue) não é Int16, Int32 nem Float32")
        }
    }

    @_lifetime(borrow self)
    public func mutableChannelData(_ index: Int) -> AVAudioPCMBuffer.MutableChannelData {
        let n = _avChannelCount(self, index)
        switch format.commonFormat {
        case .pcmFormatFloat32:
            let s = MutableSpan<Float>(_unsafeStart: floatChannelData![index], count: n)
            return .float(_overrideLifetime(s, borrowing: self))
        case .pcmFormatInt16:
            let s = MutableSpan<Int16>(_unsafeStart: int16ChannelData![index], count: n)
            return .int16(_overrideLifetime(s, borrowing: self))
        case .pcmFormatInt32:
            let s = MutableSpan<Int32>(_unsafeStart: int32ChannelData![index], count: n)
            return .int32(_overrideLifetime(s, borrowing: self))
        default:
            preconditionFailure("mutableChannelData: o formato \(format.commonFormat.rawValue) não é Int16, Int32 nem Float32")
        }
    }
}

// ---------------------------------------------------------------- arquivo, nós

extension AVAudioFile: @unchecked Sendable {}

extension AVAudioFormat: @unchecked Sendable {}

extension AVAudioFile {
    public func read(frameCount: AVAudioFrameCount) throws -> AVReadOnlyAudioPCMBuffer {
        guard let b = AVAudioPCMBuffer(pcmFormat: processingFormat, frameCapacity: max(frameCount, 1)) else {
            throw _avOSStatusError(-50, "AVAudioFile.read(frameCount:): formato de processamento sem buffer PCM")
        }
        try read(into: b, frameCount: frameCount)
        return AVReadOnlyAudioPCMBuffer(unsafeRetaining: b)
    }

    public func write(from buffer: AVReadOnlyAudioPCMBuffer) throws {
        try write(from: buffer._buffer)
    }
}

extension AVAudioNode {
    public func installAudioTap(onBus bus: AVAudioNodeBus, bufferSize: AVAudioFrameCount, format: AVAudioFormat?, tapProvider: @escaping @Sendable (AVReadOnlyAudioPCMBuffer, AVAudioTime) -> Void) throws {
        // o motor reaproveita o buffer do tap: quem recebe ganha uma cópia própria
        installTap(onBus: bus, bufferSize: bufferSize, format: format) { buffer, when in
            tapProvider(AVReadOnlyAudioPCMBuffer(copying: buffer), when)
        }
    }
}

extension AVAudioIONode {
    public var audioUnit: AudioUnit? { __audioUnit }

    public func withAudioUnit<R, E>(_ body: (borrowing AudioUnit?) throws(E) -> R) throws(E) -> R where E: Error {
        let unit = __audioUnit
        return try body(unit)
    }
}

extension AVAudioPlayerNode {
    public func scheduleBuffer(_ buffer: AVAudioPCMBuffer, atTime when: AVAudioTime? = nil, options: AVAudioPlayerNodeBufferOptions = [], completionCallbackType callbackType: AVAudioPlayerNodeCompletionCallbackType, completionHandler: (@Sendable () -> Void)?) {
        if let h = completionHandler {
            scheduleBuffer(buffer, at: when, options: options, completionCallbackType: callbackType) { _ in h() }
        } else {
            scheduleBuffer(buffer, at: when, options: options, completionCallbackType: callbackType, completionHandler: nil)
        }
    }

    public func scheduleBuffer(_ buffer: AVReadOnlyAudioPCMBuffer, atTime when: AVAudioTime? = nil, options: AVAudioPlayerNodeBufferOptions = [], completionCallbackType callbackType: AVAudioPlayerNodeCompletionCallbackType = .dataConsumed, completionHandler: (@Sendable () -> Void)? = nil) {
        scheduleBuffer(buffer._buffer, atTime: when, options: options, completionCallbackType: callbackType, completionHandler: completionHandler)
    }
}
