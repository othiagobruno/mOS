// mOS — overlay Swift do AppleArchive (libswiftAppleArchive.dylib), parte 1: os embrulhos dos objetos C, os erros, as
// flags, os hashes e os algoritmos de compressão, com os nomes e os valores do macOS. A API C é a do libSystem do mOS
// (userland/libsystem/applearchive_onda11.c), que grava e lê o formato AAR e o fluxo comprimido em blocos do macOS.
// Valores e descrições medidos no macOS 27.2 contra o AppleArchive do sistema.

import Compression
import CryptoKit
import Foundation
import System

public protocol _AAObjectTraits {
  associatedtype AAType
  static func aaDestroy(_: Self.AAType?)
}

public protocol _AAEncodableProtocol {
  init?(withAAEncodedData data: UnsafeBufferPointer<UInt8>)
  func withAAEncodedData<R>(_ body: (UnsafeBufferPointer<UInt8>) throws -> R) rethrows -> R
}

public class _AAObjectWrapper<T> where T: _AAObjectTraits {
  public typealias AAType = T.AAType
  internal let aaObject: AAType
  internal let aaObjectOwned: Bool

  public init(object aaObject: AAType, owned aaObjectOwned: Bool) {
    self.aaObject = aaObject
    self.aaObjectOwned = aaObjectOwned
  }

  deinit {
    if aaObjectOwned { T.aaDestroy(aaObject) }
  }
}

public class _AAOptionalObjectWrapper<T> where T: _AAObjectTraits {
  public typealias AAType = T.AAType
  internal var aaObject: AAType?
  internal let aaObjectOwned: Bool

  public init(object aaObject: AAType?, owned aaObjectOwned: Bool) {
    self.aaObject = aaObject
    self.aaObjectOwned = aaObjectOwned
  }

  deinit {
    if aaObjectOwned, let o = aaObject { T.aaDestroy(o) }
  }
}

public class _AAOptionalObjectWrapperWithFilter<T> where T: _AAObjectTraits {
  public typealias AAType = T.AAType
  internal var aaObject: AAType?
  internal let aaObjectOwned: Bool
  internal let aaFilter: ArchiveHeader._EntryFilterWrapper?

  public init(object aaObject: AAType?, owned aaObjectOwned: Bool, messageProc filter: ArchiveHeader._EntryFilterWrapper? = nil) {
    self.aaObject = aaObject
    self.aaObjectOwned = aaObjectOwned
    self.aaFilter = filter
  }

  deinit {
    if aaObjectOwned, let o = aaObject { T.aaDestroy(o) }
  }
}

public struct _AAHeaderTraits: _AAObjectTraits {
  public typealias AAType = __AAHeader
  public static func aaDestroy(_ object: _AAHeaderTraits.AAType?) { AAHeaderDestroy(object) }
}

public struct _AAEntryXATBlobTraits: _AAObjectTraits {
  public typealias AAType = __AAEntryXATBlob
  public static func aaDestroy(_ object: _AAEntryXATBlobTraits.AAType?) { AAEntryXATBlobDestroy(object) }
}

public struct _AAByteStreamTraits: _AAObjectTraits {
  public typealias AAType = __AAByteStream
  public static func aaDestroy(_ object: _AAByteStreamTraits.AAType?) { _ = AAByteStreamClose(object) }
}

public struct _AAArchiveStreamTraits: _AAObjectTraits {
  public typealias AAType = __AAArchiveStream
  public static func aaDestroy(_ object: _AAArchiveStreamTraits.AAType?) { _ = AAArchiveStreamClose(object) }
}

public struct _AAFieldKeySetTraits: _AAObjectTraits {
  public typealias AAType = __AAFieldKeySet
  public static func aaDestroy(_ object: _AAFieldKeySetTraits.AAType?) { AAFieldKeySetDestroy(object) }
}

public struct AEAContextTraits: _AAObjectTraits {
  public typealias AAType = __AEAContext
  public static func aaDestroy(_ object: AEAContextTraits.AAType?) { AEAContextDestroy(object) }
}

public enum ArchiveError: Hashable, Error {
  case ioError
  case invalidValue

  public static func == (a: ArchiveError, b: ArchiveError) -> Bool {
    switch (a, b) {
    case (.ioError, .ioError), (.invalidValue, .invalidValue): return true
    default: return false
    }
  }

  public func hash(into hasher: inout Hasher) {
    switch self {
    case .ioError: hasher.combine(0)
    case .invalidValue: hasher.combine(1)
    }
  }

  public var hashValue: Int {
    var h = Hasher()
    hash(into: &h)
    return h.finalize()
  }
}

public struct ArchiveFlags: Hashable, OptionSet {
  public static let ignoreOperationNotPermitted = ArchiveFlags(rawValue: 1 << 0)
  public static let archiveDeduplicateData = ArchiveFlags(rawValue: 1 << 1)
  public static let replaceAttributes = ArchiveFlags(rawValue: 1 << 3)
  public static let extractNoAutoDeduplicate = ArchiveFlags(rawValue: 1 << 4)
  public static let extractNoAutoSparse = ArchiveFlags(rawValue: 1 << 5)

  /// Nível de verbosidade nos dois bits de cima (0 a 3), como AA_FLAG_VERBOSITY_*.
  public static func verbosity(level: Int) -> ArchiveFlags {
    ArchiveFlags(rawValue: UInt64(Swift.min(Swift.max(level, 0), 3)) << 62)
  }

  public var rawValue: UInt64
  public init() { rawValue = 0 }
  public init(rawValue: UInt64) { self.rawValue = rawValue }

  public typealias ArrayLiteralElement = ArchiveFlags
  public typealias Element = ArchiveFlags
  public typealias RawValue = UInt64
}

public struct ArchiveHash: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
  public static let crc32 = ArchiveHash(rawValue: 1)
  public static let sha1 = ArchiveHash(rawValue: 2)
  public static let sha256 = ArchiveHash(rawValue: 3)
  public static let sha384 = ArchiveHash(rawValue: 4)
  public static let sha512 = ArchiveHash(rawValue: 5)
  public static let maxSize: Int = 64

  public var rawValue: UInt32
  public init(rawValue: UInt32) { self.rawValue = rawValue }

  public var size: Int {
    switch rawValue {
    case 1: return 4
    case 2: return 20
    case 3: return 32
    case 4: return 48
    case 5: return 64
    default: return 0
    }
  }

  public var description: String {
    switch rawValue {
    case 1: return "crc32"
    case 2: return "sha1"
    case 3: return "sha256"
    case 4: return "sha384"
    case 5: return "sha512"
    default: return "???"
    }
  }

  public typealias RawValue = UInt32
}

public struct ArchiveCompression: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
  public static let none = ArchiveCompression(rawValue: 0)
  public static let lz4 = ArchiveCompression(rawValue: 0x100)
  public static let zlib = ArchiveCompression(rawValue: 0x505)
  public static let lzma = ArchiveCompression(rawValue: 0x306)
  public static let lzfse = ArchiveCompression(rawValue: 0x801)
  public static let lzbitmap = ArchiveCompression(rawValue: 0x702)
  public static let lzraven = ArchiveCompression(rawValue: 0xD05)

  public init(rawValue: UInt32) { self.rawValue = rawValue }

  /// Como no macOS, o valor do Compression.Algorithm entra cru (o zlib do Compression é 0x205, não 0x505).
  public init(algo: Algorithm) { self.rawValue = UInt32(algo.rawValue.rawValue) }

  public typealias RawValue = UInt32
  public var rawValue: ArchiveCompression.RawValue

  public var description: String {
    switch rawValue {
    case 0: return "none"
    case 0x100: return "lz4"
    case 0x505: return "zlib"
    case 0x306: return "lzma"
    case 0x801: return "lzfse"
    case 0x702: return "lzbitmap"
    case 0xD05: return "lzraven"
    default: return "???"
    }
  }
}

// --- auxiliares internos

@inline(__always) internal func _aaThreads(_ n: Int) -> Int32 { Int32(clamping: n) }

internal func _aaWithPath<R>(_ p: FilePath, _ body: (UnsafePointer<CChar>) throws -> R) rethrows -> R {
  try p.string.withCString(body)
}

internal func _aaWithOptionalPath<R>(_ p: FilePath?, _ body: (UnsafePointer<CChar>?) throws -> R) rethrows -> R {
  guard let p else { return try body(nil) }
  return try p.string.withCString { try body($0) }
}
