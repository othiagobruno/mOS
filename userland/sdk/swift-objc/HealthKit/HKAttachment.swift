// mOS — overlay Swift do HealthKit: anexos (iOS 16+/macOS 13+). HKAttachmentStore.addAttachment com UTType, o
// HKAttachmentDataReader e a leitura em bytes (HKAttachment.AsyncBytes), com as assinaturas e o layout @frozen do
// .swiftinterface do SDK. Os bytes vêm do -streamDataForAttachment:dataHandler: do libSystem, em pedaços; sem banco de
// saúde ele termina com HKError.errorHealthDataUnavailable, que a leitura lança.
import Foundation
import UniformTypeIdentifiers

// ---------------------------------------------------------------- buffer de bytes (layout @frozen do SDK)

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
@usableFromInline
@frozen internal struct _AsyncBytesBuffer {
    internal var storage: AnyObject?
    @usableFromInline internal var nextPointer: UnsafeRawPointer
    @usableFromInline internal var endPointer: UnsafeRawPointer
    internal var totalBytesRead: Int = 0

    /// memória do buffer e a função que o enche (devolve quantos bytes escreveu; 0 = fim)
    internal final class _Storage {
        internal let base: UnsafeMutableRawBufferPointer
        internal let read: (UnsafeMutableRawBufferPointer, Int) async throws -> Int
        internal var finished = false
        internal init(capacity: Int, read: @escaping (UnsafeMutableRawBufferPointer, Int) async throws -> Int) {
            base = UnsafeMutableRawBufferPointer.allocate(byteCount: Swift.max(capacity, 1), alignment: 1)
            self.read = read
        }
        deinit { base.deallocate() }
    }

    @usableFromInline
    internal init(capacity: Int, readFunction: @escaping (UnsafeMutableRawBufferPointer, Int) async throws -> Int) {
        let s = _Storage(capacity: capacity, read: readFunction)
        storage = s
        nextPointer = UnsafeRawPointer(s.base.baseAddress!)
        endPointer = nextPointer
    }

    @usableFromInline
    @inline(never) internal mutating func reloadBufferAndNext() async throws -> UInt8? {
        guard let s = storage as? _Storage, !s.finished else { return nil }
        // o segundo argumento é quantos bytes já foram lidos (a posição no anexo)
        let n = try await s.read(s.base, totalBytesRead)
        if n <= 0 {
            s.finished = true
            nextPointer = UnsafeRawPointer(s.base.baseAddress!)
            endPointer = nextPointer
            return nil
        }
        totalBytesRead += n
        nextPointer = UnsafeRawPointer(s.base.baseAddress!)
        endPointer = nextPointer + n
        let byte = nextPointer.load(fromByteOffset: 0, as: UInt8.self)
        nextPointer += 1
        return byte
    }

    @inlinable @inline(__always) internal mutating func next() async throws -> UInt8? {
        if _fastPath(nextPointer != endPointer) {
            let byte = nextPointer.load(fromByteOffset: 0, as: UInt8.self)
            nextPointer += 1
            return byte
        }
        return try await reloadBufferAndNext()
    }
}

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
public struct BufferedAsyncByteIterator: AsyncIteratorProtocol {
    public typealias Element = UInt8
    @usableFromInline internal var buffer: _AsyncBytesBuffer

    internal init(capacity: Int, readFunction: @escaping (UnsafeMutableRawBufferPointer, Int) async throws -> Int) {
        buffer = _AsyncBytesBuffer(capacity: capacity, readFunction: readFunction)
    }

    @inlinable @inline(__always) public mutating func next() async throws -> UInt8? {
        return try await buffer.next()
    }
}

// ---------------------------------------------------------------- leitura em pedaços do -streamDataForAttachment:

/// recebe os pedaços do bloco do libSystem e os copia para o buffer do iterador
internal final class _HKAttachmentStream: @unchecked Sendable {
    private let store: HKAttachmentStore
    private let attachment: HKAttachment
    private let progress: Progress
    private var channel: _HKChannel<Data>? = nil
    private var pending = Data()

    internal init(store: HKAttachmentStore, attachment: HKAttachment, progress: Progress) {
        self.store = store
        self.attachment = attachment
        self.progress = progress
    }

    private func start() -> _HKChannel<Data> {
        if let ch = channel { return ch }
        let ch = _HKChannel<Data>()
        channel = ch
        _ = store.streamData(for: attachment) { chunk, error, done in
            if let error = error { ch.finish(error); return }
            if let chunk = chunk, chunk.length > 0 {
                ch.send(Data(bytes: chunk.bytes, count: Int(chunk.length)))
            }
            if done { ch.finish(nil) }
        }
        return ch
    }

    /// enche até buf.count bytes; 0 = fim do anexo
    internal func read(into buf: UnsafeMutableRawBufferPointer, offset: Int) async throws -> Int {
        let ch = start()
        while pending.isEmpty {
            guard let next = try await ch.receive() else { return 0 }
            pending = next
        }
        let n = Swift.min(buf.count, pending.count)
        pending.copyBytes(to: buf.bindMemory(to: UInt8.self).baseAddress!, count: n)
        pending.removeFirst(n)
        progress.completedUnitCount = Int64(offset + n)
        return n
    }
}

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKAttachment {
    public struct AsyncBytes: AsyncSequence {
        public typealias Element = UInt8
        internal let stream: _HKAttachmentStream
        internal let chunkSize: Int

        public func makeAsyncIterator() -> BufferedAsyncByteIterator {
            let s = stream
            return BufferedAsyncByteIterator(capacity: chunkSize) { buf, offset in
                try await s.read(into: buf, offset: offset)
            }
        }
        public typealias AsyncIterator = BufferedAsyncByteIterator
    }
}

// ---------------------------------------------------------------- HKAttachmentDataReader

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
public class HKAttachmentDataReader {
    internal let _attachment: HKAttachment
    internal let _progress: Progress
    internal let store: HKAttachmentStore

    internal init(store: HKAttachmentStore, attachment: HKAttachment) {
        self.store = store
        self._attachment = attachment
        self._progress = Progress.progress(withTotalUnitCount: Int64(Swift.max(0, attachment.size)))
    }

    public var attachment: HKAttachment { _attachment }
    /// o progresso da leitura, em bytes do anexo
    public var progress: Progress { _progress }

    /// o anexo inteiro
    public var data: Data {
        get async throws {
            var out = Data()
            var it = bytes.makeAsyncIterator()
            while let b = try await it.next() { out.append(b) }
            return out
        }
    }

    /// os bytes do anexo, lidos do banco de saúde em pedaços de 64 KiB
    public var bytes: HKAttachment.AsyncBytes { unitTest_bytesWithChunkSize(64 * 1024) }

    /// os bytes do anexo com um buffer de chunkSize bytes (o gancho de teste do HealthKit)
    public func unitTest_bytesWithChunkSize(_ chunkSize: Int) -> HKAttachment.AsyncBytes {
        HKAttachment.AsyncBytes(stream: _HKAttachmentStream(store: store, attachment: _attachment, progress: _progress),
                                chunkSize: Swift.max(1, chunkSize))
    }
}

// ---------------------------------------------------------------- HKAttachmentStore

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKAttachmentStore {
    @preconcurrency
    public func addAttachment(to object: HKObject, name: String, contentType: UTType, url: URL, metadata: [String: Any] = [:],
                              completion: @escaping @Sendable (HKAttachment?, (any Error)?) -> Void) {
        __addAttachment(to: object, name: name._bridgeToObjectiveC(), contentType: contentType._bridgeToObjectiveC(),
                        url: url._bridgeToObjectiveC(), metadata: metadata._bridgeToObjectiveC()) { a, error in
            completion(a, error.map { $0 as any Error })
        }
    }

    public func addAttachment(to object: HKObject, name: String, contentType: UTType, url: URL,
                              metadata: [String: Any] = [:]) async throws -> HKAttachment {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<HKAttachment, any Error>) in
            __addAttachment(to: object, name: name._bridgeToObjectiveC(), contentType: contentType._bridgeToObjectiveC(),
                            url: url._bridgeToObjectiveC(), metadata: metadata._bridgeToObjectiveC()) { a, error in
                if let a = a { k.resume(returning: a) } else { k.resume(throwing: _hkThrowing(error)) }
            }
        }
    }

    public func dataReader(for attachment: HKAttachment) -> HKAttachmentDataReader {
        HKAttachmentDataReader(store: self, attachment: attachment)
    }
}
