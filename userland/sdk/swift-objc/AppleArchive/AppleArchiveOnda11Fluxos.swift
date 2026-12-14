// mOS — overlay Swift do AppleArchive, parte 3: ArchiveByteStream (fluxos de bytes: arquivo, temporário, compressão e
// descompressão em blocos, pipe com buffer compartilhado, fluxo próprio) e ArchiveStream (fluxos de entradas AAR:
// codificar, decodificar, extrair para uma pasta, converter campos, fluxo próprio), sobre os AAByteStream e
// AAArchiveStream do libSystem do mOS. Um objeto nil vira ArchiveError.ioError, como no macOS (medido no 27.2).

import Foundation
import System

public protocol ArchiveByteStreamProtocol {
  func read(into buffer: UnsafeMutableRawBufferPointer) throws -> Int
  func read(into buffer: UnsafeMutableRawBufferPointer, atOffset offset: Int64) throws -> Int
  func write(from buffer: UnsafeRawBufferPointer) throws -> Int
  func write(from buffer: UnsafeRawBufferPointer, atOffset offset: Int64) throws -> Int
  func seek(toOffset offset: Int64, relativeTo origin: FileDescriptor.SeekOrigin) throws -> Int64
  func cancel()
  func close() throws
}

public protocol ArchiveStreamProtocol {
  func writeHeader(_ header: ArchiveHeader) throws
  func writeBlob(key: ArchiveHeader.FieldKey, from buffer: UnsafeRawBufferPointer) throws
  func readHeader() throws -> ArchiveHeader?
  func readBlob(key: ArchiveHeader.FieldKey, into buffer: UnsafeMutableRawBufferPointer) throws
  func cancel()
  func close() throws
}

// MARK: - ArchiveByteStream

public class ArchiveByteStream: _AAOptionalObjectWrapper<_AAByteStreamTraits>, ArchiveByteStreamProtocol {
  /// Os fluxos de que este depende (o fluxo comprimido de um fluxo de compressão...), mantidos vivos até o fim.
  internal var _aaDeps: [AnyObject] = []

  internal func _aaObj() throws -> OpaquePointer {
    guard let o = aaObject else { throw ArchiveError.ioError }
    return o
  }

  public func read(into buffer: UnsafeMutableRawBufferPointer) throws -> Int {
    let o = try _aaObj()
    guard let p = buffer.baseAddress else { return 0 }
    let r = AAByteStreamRead(o, p, buffer.count)
    if r < 0 { throw ArchiveError.ioError }
    return r
  }

  public func read(into buffer: UnsafeMutableRawBufferPointer, atOffset offset: Int64) throws -> Int {
    let o = try _aaObj()
    guard let p = buffer.baseAddress else { return 0 }
    let r = AAByteStreamPRead(o, p, buffer.count, off_t(offset))
    if r < 0 { throw ArchiveError.ioError }
    return r
  }

  public func write(from buffer: UnsafeRawBufferPointer) throws -> Int {
    let o = try _aaObj()
    guard let p = buffer.baseAddress else { return 0 }
    let r = AAByteStreamWrite(o, p, buffer.count)
    if r < 0 { throw ArchiveError.ioError }
    return r
  }

  public func write(from buffer: UnsafeRawBufferPointer, atOffset offset: Int64) throws -> Int {
    let o = try _aaObj()
    guard let p = buffer.baseAddress else { return 0 }
    let r = AAByteStreamPWrite(o, p, buffer.count, off_t(offset))
    if r < 0 { throw ArchiveError.ioError }
    return r
  }

  public func seek(toOffset offset: Int64, relativeTo origin: FileDescriptor.SeekOrigin) throws -> Int64 {
    let o = try _aaObj()
    let r = AAByteStreamSeek(o, off_t(offset), Int32(origin.rawValue))
    if r < 0 { throw ArchiveError.ioError }
    return Int64(r)
  }

  public func cancel() {
    if let o = aaObject { AAByteStreamCancel(o) }
  }

  public func close() throws {
    guard let o = aaObject else { return }
    aaObject = nil
    if AAByteStreamClose(o) < 0 { throw ArchiveError.ioError }
  }

  override public init(object aaObject: _AAOptionalObjectWrapper<_AAByteStreamTraits>.AAType?, owned aaObjectOwned: Bool) {
    super.init(object: aaObject, owned: aaObjectOwned)
  }

  internal static func _aaWrap(_ o: OpaquePointer?, keeping deps: [AnyObject] = []) -> ArchiveByteStream? {
    guard let o else { return nil }
    let s = ArchiveByteStream(object: o, owned: true)
    s._aaDeps = deps
    return s
  }

  deinit {}
}

extension ArchiveByteStream {
  public static func fileStream(path: FilePath, mode: FileDescriptor.AccessMode, options: FileDescriptor.OpenOptions,
                                permissions: FilePermissions) -> ArchiveByteStream? {
    let flags = Int32(mode.rawValue) | Int32(options.rawValue)
    return _aaWrap(_aaWithPath(path) { AAFileStreamOpenWithPath($0, flags, mode_t(permissions.rawValue)) })
  }

  public static func fileStream(fd: FileDescriptor, automaticClose: Bool = true) -> ArchiveByteStream? {
    _aaWrap(AAFileStreamOpenWithFD(fd.rawValue, automaticClose ? 1 : 0))
  }

  public static func temporaryFileStream() -> ArchiveByteStream? { _aaWrap(AATempFileStreamOpen()) }

  public static func compressionStream(using compressionAlgorithm: ArchiveCompression, writingTo compressedStream: ArchiveByteStream,
                                       blockSize: Int = (1 << 20), flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveByteStream? {
    guard let c = compressedStream.aaObject, blockSize > 0 else { return nil }
    return _aaWrap(AACompressionOutputStreamOpen(c, compressionAlgorithm.rawValue, blockSize, flags.rawValue, _aaThreads(threadCount)),
                   keeping: [compressedStream])
  }

  public static func compressionStream(appendingTo compressedStream: ArchiveByteStream, flags: ArchiveFlags = [],
                                       threadCount: Int = 0) -> ArchiveByteStream? {
    guard let c = compressedStream.aaObject else { return nil }
    return _aaWrap(AACompressionOutputStreamOpenExisting(c, flags.rawValue, _aaThreads(threadCount)), keeping: [compressedStream])
  }

  public static func decompressionStream(readingFrom compressedStream: ArchiveByteStream, flags: ArchiveFlags = [],
                                         threadCount: Int = 0) -> ArchiveByteStream? {
    guard let c = compressedStream.aaObject else { return nil }
    return _aaWrap(AADecompressionInputStreamOpen(c, flags.rawValue, _aaThreads(threadCount)), keeping: [compressedStream])
  }

  public static func randomAccessDecompressionStream(readingFrom compressedStream: ArchiveByteStream, allocationLimit: Int = Int.max,
                                                     flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveByteStream? {
    guard let c = compressedStream.aaObject else { return nil }
    let lim = allocationLimit == Int.max ? 0 : Swift.max(allocationLimit, 1)
    return _aaWrap(AADecompressionRandomAccessInputStreamOpen(c, lim, flags.rawValue, _aaThreads(threadCount)),
                   keeping: [compressedStream])
  }

  public static func sharedBufferPipe(capacity: Int) -> (output: ArchiveByteStream, input: ArchiveByteStream)? {
    guard capacity > 0 else { return nil }
    var o: OpaquePointer? = nil, i: OpaquePointer? = nil
    guard AASharedBufferPipeOpen(&o, &i, capacity) == 0, let o, let i else { return nil }
    return (ArchiveByteStream(object: o, owned: true), ArchiveByteStream(object: i, owned: true))
  }
}

extension ArchiveByteStream {
  public static func process(readingFrom input: ArchiveByteStream, writingTo output: ArchiveByteStream) throws -> Int64 {
    let r = AAByteStreamProcess(try input._aaObj(), try output._aaObj())
    if r < 0 { throw ArchiveError.ioError }
    return Int64(r)
  }
}

/// A caixa que liga um ArchiveByteStreamProtocol do usuário aos procs C; o fluxo C a solta no close.
internal final class _AAByteStreamBox {
  let instance: ArchiveByteStreamProtocol
  init(_ i: ArchiveByteStreamProtocol) { instance = i }
  static func of(_ arg: UnsafeMutableRawPointer?) -> _AAByteStreamBox {
    Unmanaged<_AAByteStreamBox>.fromOpaque(arg!).takeUnretainedValue()
  }
}

extension ArchiveByteStream {
  public static func customStream<C>(instance: C) -> ArchiveByteStream? where C: AnyObject, C: ArchiveByteStreamProtocol {
    guard let s = AACustomByteStreamOpen() else { return nil }
    let box = Unmanaged.passRetained(_AAByteStreamBox(instance))
    AACustomByteStreamSetData(s, box.toOpaque())
    AACustomByteStreamSetReadProc(s) { arg, buf, n in
      (try? _AAByteStreamBox.of(arg).instance.read(into: UnsafeMutableRawBufferPointer(start: buf, count: n))) ?? -1
    }
    AACustomByteStreamSetPReadProc(s) { arg, buf, n, off in
      (try? _AAByteStreamBox.of(arg).instance.read(into: UnsafeMutableRawBufferPointer(start: buf, count: n), atOffset: Int64(off))) ?? -1
    }
    AACustomByteStreamSetWriteProc(s) { arg, buf, n in
      (try? _AAByteStreamBox.of(arg).instance.write(from: UnsafeRawBufferPointer(start: buf, count: n))) ?? -1
    }
    AACustomByteStreamSetPWriteProc(s) { arg, buf, n, off in
      (try? _AAByteStreamBox.of(arg).instance.write(from: UnsafeRawBufferPointer(start: buf, count: n), atOffset: Int64(off))) ?? -1
    }
    AACustomByteStreamSetSeekProc(s) { arg, off, whence in
      let r = try? _AAByteStreamBox.of(arg).instance.seek(toOffset: Int64(off), relativeTo: FileDescriptor.SeekOrigin(rawValue: whence))
      return r.map { off_t($0) } ?? -1
    }
    AACustomByteStreamSetCancelProc(s) { arg in _AAByteStreamBox.of(arg).instance.cancel() }
    AACustomByteStreamSetCloseProc(s) { arg in
      let b = Unmanaged<_AAByteStreamBox>.fromOpaque(arg!)
      var r: Int32 = 0
      do { try b.takeUnretainedValue().instance.close() } catch { r = -1 }
      b.release()
      return r
    }
    return ArchiveByteStream(object: s, owned: true)
  }
}

extension ArchiveByteStream {
  internal static func _aaWith<E>(_ s: ArchiveByteStream?, _ body: (ArchiveByteStream) throws -> E) throws -> E {
    guard let s else { throw ArchiveError.ioError }
    let r: E
    do {
      r = try body(s)
    } catch {
      s.cancel()
      try? s.close()
      throw error
    }
    try s.close()
    return r
  }

  public static func withFileStream<E>(path: FilePath, mode: FileDescriptor.AccessMode, options: FileDescriptor.OpenOptions,
                                       permissions: FilePermissions, _ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(fileStream(path: path, mode: mode, options: options, permissions: permissions), body)
  }

  public static func withFileStream<E>(fd: FileDescriptor, automaticClose: Bool = true, _ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(fileStream(fd: fd, automaticClose: automaticClose), body)
  }

  public static func withTemporaryFileStream<E>(_ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(temporaryFileStream(), body)
  }

  public static func withCompressionStream<E>(using compressionAlgorithm: ArchiveCompression, writingTo compressedStream: ArchiveByteStream,
                                              blockSize: Int = (1 << 20), flags: ArchiveFlags = [], threadCount: Int = 0,
                                              _ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(compressionStream(using: compressionAlgorithm, writingTo: compressedStream, blockSize: blockSize, flags: flags,
                                  threadCount: threadCount), body)
  }

  public static func withCompressionStream<E>(appendingTo compressedStream: ArchiveByteStream, flags: ArchiveFlags = [], threadCount: Int = 0,
                                              _ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(compressionStream(appendingTo: compressedStream, flags: flags, threadCount: threadCount), body)
  }

  public static func withDecompressionStream<E>(readingFrom compressedStream: ArchiveByteStream, flags: ArchiveFlags = [], threadCount: Int = 0,
                                                _ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(decompressionStream(readingFrom: compressedStream, flags: flags, threadCount: threadCount), body)
  }

  public static func withRandomAccessDecompressionStream<E>(readingFrom compressedStream: ArchiveByteStream, allocationLimit: Int = Int.max,
                                                            flags: ArchiveFlags = [], threadCount: Int = 0,
                                                            _ body: (ArchiveByteStream) throws -> E) throws -> E {
    try _aaWith(randomAccessDecompressionStream(readingFrom: compressedStream, allocationLimit: allocationLimit, flags: flags,
                                                threadCount: threadCount), body)
  }

  public static func withStream<C, E>(wrapping instance: C, _ body: (ArchiveByteStream) throws -> E) throws -> E
  where C: AnyObject, C: ArchiveByteStreamProtocol {
    try _aaWith(customStream(instance: instance), body)
  }
}

// MARK: - ArchiveStream

public class ArchiveStream: _AAOptionalObjectWrapperWithFilter<_AAArchiveStreamTraits>, ArchiveStreamProtocol {
  internal var _aaDeps: [AnyObject] = []

  internal func _aaObj() throws -> OpaquePointer {
    guard let o = aaObject else { throw ArchiveError.ioError }
    return o
  }

  public func writeHeader(_ header: ArchiveHeader) throws {
    if AAArchiveStreamWriteHeader(try _aaObj(), header.aaObject) < 0 { throw ArchiveError.ioError }
  }

  public func writeBlob(key: ArchiveHeader.FieldKey, from buffer: UnsafeRawBufferPointer) throws {
    if AAArchiveStreamWriteBlob(try _aaObj(), key._aaKey, buffer.baseAddress, buffer.count) < 0 { throw ArchiveError.ioError }
  }

  public func readHeader() throws -> ArchiveHeader? {
    var h: OpaquePointer? = nil
    let r = AAArchiveStreamReadHeader(try _aaObj(), &h)
    if r < 0 { AAHeaderDestroy(h); throw ArchiveError.ioError }
    guard r > 0, let h else { AAHeaderDestroy(h); return nil }
    return ArchiveHeader(_aaWrapping: h, owned: true)
  }

  public func readBlob(key: ArchiveHeader.FieldKey, into buffer: UnsafeMutableRawBufferPointer) throws {
    if AAArchiveStreamReadBlob(try _aaObj(), key._aaKey, buffer.baseAddress, buffer.count) < 0 { throw ArchiveError.ioError }
  }

  public func cancel() {
    if let o = aaObject { AAArchiveStreamCancel(o) }
  }

  public func close() throws {
    guard let o = aaObject else { return }
    aaObject = nil
    if AAArchiveStreamClose(o) < 0 { throw ArchiveError.ioError }
  }

  override public init(object aaObject: _AAOptionalObjectWrapperWithFilter<_AAArchiveStreamTraits>.AAType?, owned aaObjectOwned: Bool,
                       messageProc filter: ArchiveHeader._EntryFilterWrapper? = nil) {
    super.init(object: aaObject, owned: aaObjectOwned, messageProc: filter)
  }

  internal static func _aaWrap(_ o: OpaquePointer?, filter: ArchiveHeader._EntryFilterWrapper?, keeping deps: [AnyObject]) -> ArchiveStream? {
    guard let o else { return nil }
    let s = ArchiveStream(object: o, owned: true, messageProc: filter)
    s._aaDeps = deps
    return s
  }

  deinit {}
}

extension ArchiveStream {
  public func writeDirectoryContents(archiveFrom directory: FilePath, path: FilePath? = nil, keySet: ArchiveHeader.FieldKeySet,
                                     selectUsing filter: ArchiveHeader.EntryFilter? = nil, flags: ArchiveFlags = [],
                                     threadCount: Int = 0) throws {
    let o = try _aaObj()
    let w = ArchiveHeader._EntryFilterWrapper._make(filter)
    let arg = w?._arg
    let n = _aaThreads(threadCount)
    let r: Int32 = withExtendedLifetime(w) {
      _aaWithPath(directory) { d in
        _aaWithOptionalPath(path) { p in
          guard let pl = AAPathListCreateWithDirectoryContents(d, p, arg, _aaProc(w), flags.rawValue, n) else { return -1 }
          defer { AAPathListDestroy(pl) }
          return AAArchiveStreamWritePathList(o, pl, keySet.aaObject, d, arg, _aaProc(w), flags.rawValue, n)
        }
      }
    }
    if r < 0 { throw ArchiveError.ioError }
  }
}

extension ArchiveStream {
  public static func process(readingFrom input: ArchiveStream, writingTo output: ArchiveStream, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                             flags: ArchiveFlags = [], threadCount: Int = 0) throws -> Int {
    let w = ArchiveHeader._EntryFilterWrapper._make(filter)
    let i = try input._aaObj(), o = try output._aaObj()
    let r = withExtendedLifetime(w) {
      AAArchiveStreamProcess(i, o, w?._arg, _aaProc(w), flags.rawValue, _aaThreads(threadCount))
    }
    if r < 0 { throw ArchiveError.ioError }
    return r
  }
}

extension ArchiveStream {
  public static func encodeStream(writingTo stream: ArchiveByteStream, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                  flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveStream? {
    guard let b = stream.aaObject else { return nil }
    let w = ArchiveHeader._EntryFilterWrapper._make(filter)
    return _aaWrap(AAEncodeArchiveOutputStreamOpen(b, w?._arg, _aaProc(w), flags.rawValue, _aaThreads(threadCount)), filter: w, keeping: [stream])
  }

  public static func decodeStream(readingFrom stream: ArchiveByteStream, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                  flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveStream? {
    guard let b = stream.aaObject else { return nil }
    let w = ArchiveHeader._EntryFilterWrapper._make(filter)
    return _aaWrap(AADecodeArchiveInputStreamOpen(b, w?._arg, _aaProc(w), flags.rawValue, _aaThreads(threadCount)), filter: w, keeping: [stream])
  }

  public static func extractStream(extractingTo directory: FilePath, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                   flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveStream? {
    let w = ArchiveHeader._EntryFilterWrapper._make(filter)
    let o = _aaWithPath(directory) { AAExtractArchiveOutputStreamOpen($0, w?._arg, _aaProc(w), flags.rawValue, _aaThreads(threadCount)) }
    return _aaWrap(o, filter: w, keeping: [])
  }

  public static func convertStream(writingTo stream: ArchiveStream, insertKeySet: ArchiveHeader.FieldKeySet, removeKeySet: ArchiveHeader.FieldKeySet,
                                   selectUsing filter: ArchiveHeader.EntryFilter? = nil, flags: ArchiveFlags = [],
                                   threadCount: Int = 0) -> ArchiveStream? {
    guard let a = stream.aaObject else { return nil }
    let w = ArchiveHeader._EntryFilterWrapper._make(filter)
    return _aaWrap(AAConvertArchiveOutputStreamOpen(a, insertKeySet.aaObject, removeKeySet.aaObject, w?._arg, _aaProc(w), flags.rawValue,
                                                    _aaThreads(threadCount)), filter: w, keeping: [stream])
  }
}

/// A caixa que liga um ArchiveStreamProtocol do usuário aos procs C; o fluxo C a solta no close.
internal final class _AAArchiveStreamBox {
  let instance: ArchiveStreamProtocol
  init(_ i: ArchiveStreamProtocol) { instance = i }
  static func of(_ arg: UnsafeMutableRawPointer?) -> _AAArchiveStreamBox {
    Unmanaged<_AAArchiveStreamBox>.fromOpaque(arg!).takeUnretainedValue()
  }
}

extension ArchiveStream {
  public static func customStream<C>(instance: C) -> ArchiveStream? where C: AnyObject, C: ArchiveStreamProtocol {
    guard let s = AACustomArchiveStreamOpen() else { return nil }
    let box = Unmanaged.passRetained(_AAArchiveStreamBox(instance))
    AACustomArchiveStreamSetData(s, box.toOpaque())
    AACustomArchiveStreamSetWriteHeaderProc(s) { arg, h in
      guard let c = AAHeaderClone(h) else { return -1 }
      do { try _AAArchiveStreamBox.of(arg).instance.writeHeader(ArchiveHeader(_aaWrapping: c, owned: true)) } catch { return -1 }
      return 0
    }
    AACustomArchiveStreamSetWriteBlobProc(s) { arg, key, buf, n in
      do {
        try _AAArchiveStreamBox.of(arg).instance.writeBlob(key: ArchiveHeader.FieldKey(_aaRaw: key.ikey),
                                                           from: UnsafeRawBufferPointer(start: buf, count: n))
      } catch { return -1 }
      return 0
    }
    AACustomArchiveStreamSetReadHeaderProc(s) { arg, hp in
      let h: ArchiveHeader?
      do { h = try _AAArchiveStreamBox.of(arg).instance.readHeader() } catch { return -1 }
      guard let h else { return 0 }
      if let cur = hp.pointee {
        return AAHeaderAssign(cur, h.aaObject) < 0 ? -1 : 1
      }
      guard let c = AAHeaderClone(h.aaObject) else { return -1 }
      hp.pointee = c
      return 1
    }
    AACustomArchiveStreamSetReadBlobProc(s) { arg, key, buf, n in
      do {
        try _AAArchiveStreamBox.of(arg).instance.readBlob(key: ArchiveHeader.FieldKey(_aaRaw: key.ikey),
                                                          into: UnsafeMutableRawBufferPointer(start: buf, count: n))
      } catch { return -1 }
      return 0
    }
    AACustomArchiveStreamSetCancelProc(s) { arg in _AAArchiveStreamBox.of(arg).instance.cancel() }
    AACustomArchiveStreamSetCloseProc(s) { arg in
      let b = Unmanaged<_AAArchiveStreamBox>.fromOpaque(arg!)
      var r: Int32 = 0
      do { try b.takeUnretainedValue().instance.close() } catch { r = -1 }
      b.release()
      return r
    }
    return ArchiveStream(object: s, owned: true)
  }
}

extension ArchiveStream {
  internal static func _aaWith<E>(_ s: ArchiveStream?, _ body: (ArchiveStream) throws -> E) throws -> E {
    guard let s else { throw ArchiveError.ioError }
    let r: E
    do {
      r = try body(s)
    } catch {
      s.cancel()
      try? s.close()
      throw error
    }
    try s.close()
    return r
  }

  public static func withEncodeStream<E>(writingTo stream: ArchiveByteStream, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                         flags: ArchiveFlags = [], threadCount: Int = 0, _ body: (ArchiveStream) throws -> E) throws -> E {
    try _aaWith(encodeStream(writingTo: stream, selectUsing: filter, flags: flags, threadCount: threadCount), body)
  }

  public static func withDecodeStream<E>(readingFrom stream: ArchiveByteStream, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                         flags: ArchiveFlags = [], threadCount: Int = 0, _ body: (ArchiveStream) throws -> E) throws -> E {
    try _aaWith(decodeStream(readingFrom: stream, selectUsing: filter, flags: flags, threadCount: threadCount), body)
  }

  public static func withExtractStream<E>(extractingTo directory: FilePath, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                          flags: ArchiveFlags = [], threadCount: Int = 0, _ body: (ArchiveStream) throws -> E) throws -> E {
    try _aaWith(extractStream(extractingTo: directory, selectUsing: filter, flags: flags, threadCount: threadCount), body)
  }

  public static func withConvertStream<E>(writingTo stream: ArchiveStream, insertKeySet: ArchiveHeader.FieldKeySet,
                                          removeKeySet: ArchiveHeader.FieldKeySet, selectUsing filter: ArchiveHeader.EntryFilter? = nil,
                                          flags: ArchiveFlags = [], threadCount: Int = 0, _ body: (ArchiveStream) throws -> E) throws -> E {
    try _aaWith(convertStream(writingTo: stream, insertKeySet: insertKeySet, removeKeySet: removeKeySet, selectUsing: filter, flags: flags,
                              threadCount: threadCount), body)
  }

  public static func withStream<C, E>(wrapping instance: C, _ body: (ArchiveStream) throws -> E) throws -> E
  where C: AnyObject, C: ArchiveStreamProtocol {
    try _aaWith(customStream(instance: instance), body)
  }
}
