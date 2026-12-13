// mOS — overlay Foundation: URL.resourceBytes (URL.AsyncBytes) e o _AsyncBytesBuffer, com o layout e os nomes da Apple.
// O buffer é @frozen e o next() dele é @inlinable: o iterador compilado no app lê nextPointer/endPointer direto e só
// chama reloadBufferAndNext() quando o bloco esvazia. Quem enche o bloco: read(2) no arquivo para URL de arquivo, o
// URLSession (data(from:)) para as outras.
import Darwin

/// o armazenamento do _AsyncBytesBuffer: o bloco de bytes e quem o enche de novo
internal final class _MOSAsyncBytesStorage: @unchecked Sendable {
    internal let base: UnsafeMutableRawPointer
    internal let capacity: Int
    /// enche o bloco e devolve quantos bytes escreveu (0: acabou)
    internal var refill: ((UnsafeMutableRawBufferPointer) async throws -> Int)?

    internal init(capacity: Int) {
        self.capacity = Swift.max(capacity, 1)
        base = UnsafeMutableRawPointer.allocate(byteCount: self.capacity, alignment: 16)
    }

    deinit { base.deallocate() }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
@usableFromInline
@frozen internal struct _AsyncBytesBuffer: @unchecked Sendable {
    internal var storage: AnyObject? = nil
    @usableFromInline
    internal var nextPointer: UnsafeMutableRawPointer
    @usableFromInline
    internal var endPointer: UnsafeMutableRawPointer

    @usableFromInline
    internal init(capacity: Int) {
        let s = _MOSAsyncBytesStorage(capacity: capacity)
        storage = s
        nextPointer = s.base
        endPointer = s.base
    }

    @usableFromInline
    @inline(never)
    internal mutating func reloadBufferAndNext() async throws -> UInt8? {
        guard let s = storage as? _MOSAsyncBytesStorage, let refill = s.refill else { return nil }
        nextPointer = s.base
        endPointer = s.base
        let n: Int
        do {
            n = try await refill(UnsafeMutableRawBufferPointer(start: s.base, count: s.capacity))
        } catch {
            s.refill = nil
            throw error
        }
        guard n > 0 else { s.refill = nil; return nil }
        endPointer = s.base + Swift.min(n, s.capacity)
        nextPointer = s.base + 1
        return s.base.load(as: UInt8.self)
    }

    @inlinable @inline(__always)
    internal mutating func next() async throws -> UInt8? {
        if _fastPath(nextPointer != endPointer) {
            let byte = nextPointer.load(fromByteOffset: 0, as: UInt8.self)
            nextPointer = nextPointer + 1
            return byte
        }
        return try await reloadBufferAndNext()
    }
}

/// a fonte dos bytes de um URL: o arquivo em blocos, ou o corpo inteiro pelo URLSession
internal final class _MOSURLByteSource: @unchecked Sendable {
    private let url: URL
    private var fd: Int32 = -1
    private var opened = false
    private var remote: Data? = nil
    private var offset = 0

    internal init(_ url: URL) { self.url = url }

    deinit { if fd >= 0 { _ = Darwin.close(fd) } }

    internal func read(into buf: UnsafeMutableRawBufferPointer) async throws -> Int {
        if url.isFileURL { return try readFile(into: buf) }
        if remote == nil { remote = try await URLSession.shared.data(from: url).0 }
        guard let d = remote, offset < d.count else { return 0 }
        let n = Swift.min(buf.count, d.count - offset)
        let lo = d.startIndex + offset
        _ = d[lo..<lo + n].copyBytes(to: UnsafeMutableRawBufferPointer(rebasing: buf[0..<n]))
        offset += n
        return n
    }

    private func readFile(into buf: UnsafeMutableRawBufferPointer) throws -> Int {
        if !opened {
            opened = true
            fd = Darwin.open(url.path, O_RDONLY)
            if fd < 0 { throw _mosFileReadError(errno, url) }
        }
        guard fd >= 0 else { return 0 }
        while true {
            let n = Darwin.read(fd, buf.baseAddress, buf.count)
            if n > 0 { return n }
            if n == 0 { _ = Darwin.close(fd); fd = -1; return 0 }
            if errno == EINTR { continue }
            throw _mosFileReadError(errno, url)
        }
    }
}

/// o CocoaError de leitura de arquivo para um errno, como o Foundation da Apple
fileprivate func _mosFileReadError(_ e: Int32, _ url: URL) -> Error {
    let code: CocoaError.Code
    switch e {
    case ENOENT, ENOTDIR: code = .fileReadNoSuchFile
    case EACCES, EPERM: code = .fileReadNoPermission
    default: code = .fileReadUnknown
    }
    return CocoaError(code, userInfo: [NSURLErrorKey: url])
}

extension URL {
    @available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
    public struct AsyncBytes: AsyncSequence, Sendable {
        public typealias Element = UInt8
        internal let url: URL

        @frozen
        public struct AsyncIterator: AsyncIteratorProtocol, Sendable {
            @usableFromInline
            internal var buffer: _AsyncBytesBuffer = _AsyncBytesBuffer(capacity: 0)

            internal init(url: URL) {
                buffer = _AsyncBytesBuffer(capacity: 16 * 1024)
                let source = _MOSURLByteSource(url)
                (buffer.storage as? _MOSAsyncBytesStorage)?.refill = { try await source.read(into: $0) }
            }

            @inlinable @inline(__always)
            public mutating func next() async throws -> UInt8? {
                try await buffer.next()
            }
        }

        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator(url: url) }
    }

    @available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
    public var resourceBytes: AsyncBytes { AsyncBytes(url: self) }
}
