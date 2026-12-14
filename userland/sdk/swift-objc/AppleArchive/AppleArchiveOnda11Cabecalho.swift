// mOS — overlay Swift do AppleArchive, parte 2: ArchiveHeader (o cabeçalho de uma entrada AAR) e os tipos aninhados
// (FieldKey, Field, FieldType, EntryType, EntryMessage, EntryMessageStatus, EntryAttributes, o filtro de mensagens),
// FieldKeySet e EntryXATBlob. Tudo sobre os objetos C AAHeader/AAFieldKeySet/AAEntryXATBlob do libSystem do mOS.
// Descrições e valores medidos no macOS 27.2 (por exemplo, a mensagem 50, processExclude, descreve-se "???" lá também).

import Foundation
import System

public class ArchiveHeader: _AAObjectWrapper<_AAHeaderTraits>, _AAEncodableProtocol {
  required public init() {
    guard let h = AAHeaderCreate() else { fatalError("AAHeaderCreate: sem memória") }
    super.init(object: h, owned: true)
  }

  internal init(_aaWrapping h: OpaquePointer, owned: Bool) {
    super.init(object: h, owned: owned)
  }

  public init?(keySet: ArchiveHeader.FieldKeySet, directory: FilePath, path: FilePath, flags: ArchiveFlags) {
    let h = _aaWithPath(directory) { d in
      _aaWithPath(path) { p in AAHeaderCreateWithPath(keySet.aaObject, d, p, flags.rawValue) }
    }
    guard let h else { return nil }
    super.init(object: h, owned: true)
  }

  public init(copying s: ArchiveHeader) {
    guard let h = AAHeaderClone(s.aaObject) else { fatalError("AAHeaderClone: sem memória") }
    super.init(object: h, owned: true)
  }

  public func field(forKey key: ArchiveHeader.FieldKey) -> ArchiveHeader.Field? {
    let i = AAHeaderGetKeyIndex(aaObject, key._aaKey)
    if i < 0 { return nil }
    return _aaField(at: UInt32(i))
  }

  required public init?(withAAEncodedData data: UnsafeBufferPointer<UInt8>) {
    guard let base = data.baseAddress, let h = AAHeaderCreateWithEncodedData(data.count, base) else { return nil }
    super.init(object: h, owned: true)
  }

  public func withAAEncodedData<R>(_ body: (UnsafeBufferPointer<UInt8>) throws -> R) rethrows -> R {
    let n = AAHeaderGetEncodedSize(aaObject)
    let p = AAHeaderGetEncodedData(aaObject)
    return try body(UnsafeBufferPointer(start: p, count: p == nil ? 0 : n))
  }

  deinit {}

  // leitura e escrita de um campo pelo índice (i >= count acrescenta)
  internal func _aaField(at i: UInt32) -> ArchiveHeader.Field {
    let h = aaObject
    let key = FieldKey(_aaRaw: AAHeaderGetFieldKey(h, i).ikey)
    switch UInt32(bitPattern: AAHeaderGetFieldType(h, i)) {
    case FieldType.uint.rawValue:
      var v: UInt64 = 0
      _ = AAHeaderGetFieldUInt(h, i, &v)
      return .uint(key: key, value: v)
    case FieldType.string.rawValue:
      var n = 0
      _ = AAHeaderGetFieldString(h, i, 0, nil, &n)
      let s = [CChar](unsafeUninitializedCapacity: n + 1) { b, c in
        _ = AAHeaderGetFieldString(h, i, n + 1, b.baseAddress, nil)
        c = n + 1
      }
      return .string(key: key, value: String(decoding: s.prefix(n).map { UInt8(bitPattern: $0) }, as: UTF8.self))
    case FieldType.hash.rawValue:
      var fn: UInt32 = 0
      var buf = ContiguousArray<UInt8>(repeating: 0, count: ArchiveHash.maxSize)
      _ = buf.withUnsafeMutableBufferPointer { AAHeaderGetFieldHash(h, i, $0.count, &fn, $0.baseAddress) }
      let hf = ArchiveHash(rawValue: fn)
      return .hash(key: key, hashFunction: hf, value: ContiguousArray(buf.prefix(hf.size)))
    case FieldType.timespec.rawValue:
      var t = timespec()
      _ = AAHeaderGetFieldTimespec(h, i, &t)
      return .timespec(key: key, value: t)
    case FieldType.blob.rawValue:
      var size: UInt64 = 0, off: UInt64 = 0
      _ = AAHeaderGetFieldBlob(h, i, &size, &off)
      return .blob(key: key, size: size, offset: off)
    default:
      return .flag(key: key)
    }
  }

  internal func _aaSet(_ f: ArchiveHeader.Field, at i: UInt32) {
    let h = aaObject
    let r: Int32
    switch f {
    case .flag(let k):
      r = AAHeaderSetFieldFlag(h, i, k._aaKey)
    case .uint(let k, let v):
      r = AAHeaderSetFieldUInt(h, i, k._aaKey, v)
    case .string(let k, let v):
      var u = Array(v.utf8)
      let n = u.count
      u.append(0)
      r = u.withUnsafeBufferPointer { b in
        b.baseAddress!.withMemoryRebound(to: CChar.self, capacity: n + 1) { AAHeaderSetFieldString(h, i, k._aaKey, $0, n) }
      }
    case .hash(let k, let fn, let v):
      precondition(fn.size > 0 && v.count >= fn.size, "hash com tamanho errado para \(fn)")
      r = v.withUnsafeBufferPointer { AAHeaderSetFieldHash(h, i, k._aaKey, fn.rawValue, $0.baseAddress!) }
    case .timespec(let k, let v):
      var t = v
      r = AAHeaderSetFieldTimespec(h, i, k._aaKey, &t)
    case .blob(let k, let size, _):
      r = AAHeaderSetFieldBlob(h, i, k._aaKey, size)
    }
    precondition(r == 0, "campo inválido no cabeçalho")
  }
}

extension ArchiveHeader: RandomAccessCollection, MutableCollection {
  public var startIndex: Int { 0 }
  public var endIndex: Int { Int(AAHeaderGetFieldCount(aaObject)) }

  public subscript(i: Int) -> ArchiveHeader.Field {
    get {
      precondition(i >= 0 && i < endIndex, "índice fora do cabeçalho")
      return _aaField(at: UInt32(i))
    }
    set {
      precondition(i >= 0 && i < endIndex, "índice fora do cabeçalho")
      _aaSet(newValue, at: UInt32(i))
    }
  }

  public func removeAll() { _ = AAHeaderClear(aaObject) }

  public func remove(at i: Int) -> ArchiveHeader.Field {
    let f = self[i]
    _ = AAHeaderRemoveField(aaObject, UInt32(i))
    return f
  }

  public func append(_ newElement: ArchiveHeader.Field) { _aaSet(newElement, at: UInt32.max) }

  public typealias Element = ArchiveHeader.Field
  public typealias Index = Int
  public typealias Indices = Range<Int>
  public typealias Iterator = IndexingIterator<ArchiveHeader>
  public typealias SubSequence = Slice<ArchiveHeader>
}

extension ArchiveHeader {
  public struct _FieldTypes: RandomAccessCollection {
    public let base: ArchiveHeader
    public var startIndex: Int { 0 }
    public var endIndex: Int { base.endIndex }
    public subscript(i: Int) -> ArchiveHeader.FieldType {
      ArchiveHeader.FieldType(rawValue: UInt32(bitPattern: AAHeaderGetFieldType(base.aaObject, UInt32(i))))
    }
    public typealias Element = ArchiveHeader.FieldType
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<ArchiveHeader._FieldTypes>
    public typealias SubSequence = Slice<ArchiveHeader._FieldTypes>
  }

  public struct _FieldKeys: RandomAccessCollection {
    public let base: ArchiveHeader
    public var startIndex: Int { 0 }
    public var endIndex: Int { base.endIndex }
    public subscript(i: Int) -> ArchiveHeader.FieldKey {
      ArchiveHeader.FieldKey(_aaRaw: AAHeaderGetFieldKey(base.aaObject, UInt32(i)).ikey)
    }
    public func _customIndexOfEquatableElement(_ element: ArchiveHeader.FieldKey) -> Int?? {
      let i = AAHeaderGetKeyIndex(base.aaObject, element._aaKey)
      return .some(i < 0 ? nil : Int(i))
    }
    public typealias Element = ArchiveHeader.FieldKey
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<ArchiveHeader._FieldKeys>
    public typealias SubSequence = Slice<ArchiveHeader._FieldKeys>
  }

  public var fieldType: ArchiveHeader._FieldTypes { _FieldTypes(base: self) }
  public var fieldKey: ArchiveHeader._FieldKeys { _FieldKeys(base: self) }
}

extension ArchiveHeader {
  public var entryType: ArchiveHeader.EntryType? {
    guard case .uint(_, let v)? = field(forKey: FieldKey(_aaRaw: 0x505954)) else { return nil }   // "TYP"
    return EntryType(rawValue: UInt32(truncatingIfNeeded: v))
  }

  public var entryPath: FilePath? {
    guard case .string(_, let v)? = field(forKey: FieldKey(_aaRaw: 0x544150)) else { return nil }   // "PAT"
    return FilePath(v)
  }
}

extension ArchiveHeader {
  public struct FieldKey: Equatable, Hashable, CustomStringConvertible {
    internal let _aaRaw: UInt32

    internal init(_aaRaw raw: UInt32) { _aaRaw = raw & 0xffffff }

    /// Exatamente 3 caracteres ASCII, como no macOS (outro tamanho para o programa).
    public init(_ key: String) {
      let u = Array(key.utf8)
      precondition(u.count == 3, "a chave do campo tem 3 caracteres")
      _aaRaw = UInt32(u[0]) | UInt32(u[1]) << 8 | UInt32(u[2]) << 16
    }

    internal var _aaKey: AAFieldKey { AAFieldKey(ikey: _aaRaw) }

    public var description: String {
      String(decoding: [UInt8(_aaRaw & 0xff), UInt8((_aaRaw >> 8) & 0xff), UInt8((_aaRaw >> 16) & 0xff)], as: UTF8.self)
    }

    public static func == (lhs: ArchiveHeader.FieldKey, rhs: ArchiveHeader.FieldKey) -> Bool { lhs._aaRaw == rhs._aaRaw }
    public func hash(into hasher: inout Hasher) { hasher.combine(_aaRaw) }
    public var hashValue: Int {
      var h = Hasher()
      hash(into: &h)
      return h.finalize()
    }
  }
}

extension ArchiveHeader {
  public enum Field {
    case flag(key: ArchiveHeader.FieldKey)
    case uint(key: ArchiveHeader.FieldKey, value: UInt64)
    case string(key: ArchiveHeader.FieldKey, value: String)
    case hash(key: ArchiveHeader.FieldKey, hashFunction: ArchiveHash, value: ContiguousArray<UInt8>)
    case timespec(key: ArchiveHeader.FieldKey, value: timespec)
    case blob(key: ArchiveHeader.FieldKey, size: UInt64, offset: UInt64 = 0)

    public var type: ArchiveHeader.FieldType {
      switch self {
      case .flag: return .flag
      case .uint: return .uint
      case .string: return .string
      case .hash: return .hash
      case .timespec: return .timespec
      case .blob: return .blob
      }
    }

    public var key: ArchiveHeader.FieldKey {
      switch self {
      case .flag(let k), .uint(let k, _), .string(let k, _), .hash(let k, _, _), .timespec(let k, _), .blob(let k, _, _):
        return k
      }
    }
  }
}

extension ArchiveHeader {
  public struct FieldType: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let flag = FieldType(rawValue: 0)
    public static let uint = FieldType(rawValue: 1)
    public static let string = FieldType(rawValue: 2)
    public static let hash = FieldType(rawValue: 3)
    public static let timespec = FieldType(rawValue: 4)
    public static let blob = FieldType(rawValue: 5)

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 0: return "flag"
      case 1: return "uint"
      case 2: return "string"
      case 3: return "hash"
      case 4: return "timespec"
      case 5: return "blob"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }

  public struct EntryType: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let regularFile = EntryType(rawValue: 70)       // F
    public static let directory = EntryType(rawValue: 68)         // D
    public static let link = EntryType(rawValue: 76)              // L
    public static let fifo = EntryType(rawValue: 80)              // P
    public static let characterSpecial = EntryType(rawValue: 67)  // C
    public static let blockSpecial = EntryType(rawValue: 66)      // B
    public static let socket = EntryType(rawValue: 83)            // S
    public static let whiteout = EntryType(rawValue: 87)          // W
    public static let door = EntryType(rawValue: 82)              // R
    public static let port = EntryType(rawValue: 84)              // T
    public static let metadata = EntryType(rawValue: 77)          // M

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 70: return "regularFile"
      case 68: return "directory"
      case 76: return "link"
      case 80: return "fifo"
      case 67: return "characterSpecial"
      case 66: return "blockSpecial"
      case 83: return "socket"
      case 87: return "whiteout"
      case 82: return "door"
      case 84: return "port"
      case 77: return "metadata"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }

  public struct EntryMessage: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let searchPruneDirectory = EntryMessage(rawValue: 10)
    public static let searchExclude = EntryMessage(rawValue: 11)
    public static let searchFail = EntryMessage(rawValue: 12)
    public static let extractBegin = EntryMessage(rawValue: 20)
    public static let extractEnd = EntryMessage(rawValue: 21)
    public static let extractFail = EntryMessage(rawValue: 22)
    public static let extractAttributes = EntryMessage(rawValue: 23)
    public static let extractXAT = EntryMessage(rawValue: 24)
    public static let extractACL = EntryMessage(rawValue: 25)
    public static let convertExclude = EntryMessage(rawValue: 40)
    public static let encodeScanning = EntryMessage(rawValue: 30)
    public static let encodeWriting = EntryMessage(rawValue: 31)
    public static let decodeReading = EntryMessage(rawValue: 60)
    public static let processExclude = EntryMessage(rawValue: 50)

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 10: return "searchPruneDirectory"
      case 11: return "searchExclude"
      case 12: return "searchFail"
      case 20: return "extractBegin"
      case 21: return "extractEnd"
      case 22: return "extractFail"
      case 23: return "extractAttributes"
      case 24: return "extractXAT"
      case 25: return "extractACL"
      case 30: return "encodeScanning"
      case 31: return "encodeWriting"
      case 40: return "convertExclude"
      case 60: return "decodeReading"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }

  public struct EntryMessageStatus: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let ok = EntryMessageStatus(rawValue: 0)
    public static let skip = EntryMessageStatus(rawValue: 1)
    public static let cancel = EntryMessageStatus(rawValue: -1)

    public var rawValue: Int32
    public init(rawValue: Int32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 0: return "ok"
      case 1: return "skip"
      case -1: return "cancel"
      default: return "???"
      }
    }

    public typealias RawValue = Int32
  }
}

extension ArchiveHeader {
  /// Os atributos que a extração vai aplicar à entrada (mensagem extractAttributes); mudar um valor aqui muda o que
  /// é aplicado no disco, e nil tira o atributo.
  public class EntryAttributes {
    internal let _aa: UnsafeMutablePointer<AAEntryAttributes>

    internal init(_aa p: UnsafeMutablePointer<AAEntryAttributes>) { _aa = p }

    private func _u(_ bit: UInt32, _ kp: WritableKeyPath<AAEntryAttributes, UInt32>) -> UInt32? {
      _aa.pointee.bits & bit != 0 ? _aa.pointee[keyPath: kp] : nil
    }
    private func _setU(_ bit: UInt32, _ kp: WritableKeyPath<AAEntryAttributes, UInt32>, _ v: UInt32?) {
      if let v { _aa.pointee[keyPath: kp] = v; _aa.pointee.bits |= bit } else { _aa.pointee.bits &= ~bit }
    }
    private func _t(_ bit: UInt32, _ kp: WritableKeyPath<AAEntryAttributes, timespec>) -> timespec? {
      _aa.pointee.bits & bit != 0 ? _aa.pointee[keyPath: kp] : nil
    }
    private func _setT(_ bit: UInt32, _ kp: WritableKeyPath<AAEntryAttributes, timespec>, _ v: timespec?) {
      if let v { _aa.pointee[keyPath: kp] = v; _aa.pointee.bits |= bit } else { _aa.pointee.bits &= ~bit }
    }

    public var uid: UInt32? { get { _u(1, \.uid) } set { _setU(1, \.uid, newValue) } }
    public var gid: UInt32? { get { _u(2, \.gid) } set { _setU(2, \.gid, newValue) } }
    public var flg: UInt32? { get { _u(4, \.flg) } set { _setU(4, \.flg, newValue) } }
    public var mod: UInt32? { get { _u(8, \.mod) } set { _setU(8, \.mod, newValue) } }
    public var mtm: timespec? { get { _t(64, \.mtm) } set { _setT(64, \.mtm, newValue) } }
    public var ctm: timespec? { get { _t(32, \.ctm) } set { _setT(32, \.ctm, newValue) } }
    public var btm: timespec? { get { _t(16, \.btm) } set { _setT(16, \.btm, newValue) } }

    deinit {}
  }
}

extension ArchiveHeader {
  public enum EntryFilterData {
    case header(ArchiveHeader)
    case entryAttributes(ArchiveHeader.EntryAttributes)
    case entryXAT(ArchiveHeader.EntryXATBlob)
  }

  public typealias EntryFilter = (ArchiveHeader.EntryMessage, FilePath, ArchiveHeader.EntryFilterData?) -> ArchiveHeader.EntryMessageStatus

  public class _EntryFilterWrapper {
    internal let _filter: ArchiveHeader.EntryFilter

    internal init(_ filter: @escaping ArchiveHeader.EntryFilter) { _filter = filter }

    internal static func _make(_ f: ArchiveHeader.EntryFilter?) -> _EntryFilterWrapper? { f.map { _EntryFilterWrapper($0) } }

    internal var _arg: UnsafeMutableRawPointer { Unmanaged.passUnretained(self).toOpaque() }

    internal func _call(_ msg: UInt32, _ path: UnsafePointer<CChar>, _ data: UnsafeMutableRawPointer?) -> Int32 {
      let m = EntryMessage(rawValue: msg)
      var d: EntryFilterData? = nil
      if let data {
        switch msg {
        case 20, 40, 50, 60:
          d = .header(ArchiveHeader(_aaWrapping: OpaquePointer(data), owned: false))
        case 23:
          d = .entryAttributes(EntryAttributes(_aa: data.assumingMemoryBound(to: AAEntryAttributes.self)))
        case 24:
          d = .entryXAT(EntryXATBlob(_aaWrapping: OpaquePointer(data), owned: false))
        default:
          break
        }
      }
      return _filter(m, FilePath(String(cString: path)), d).rawValue
    }

    deinit {}
  }
}

/// O proc C que o libSystem chama para cada mensagem; arg é o _EntryFilterWrapper (não retido).
internal let _aaMessageProc: AAEntryMessageProc = { arg, msg, path, data in
  guard let arg else { return 0 }
  return Unmanaged<ArchiveHeader._EntryFilterWrapper>.fromOpaque(arg).takeUnretainedValue()._call(msg, path, data)
}

internal func _aaProc(_ w: ArchiveHeader._EntryFilterWrapper?) -> AAEntryMessageProc? { w == nil ? nil : _aaMessageProc }

// MARK: - FieldKeySet

extension ArchiveHeader {
  final public class FieldKeySet: _AAObjectWrapper<_AAFieldKeySetTraits> {
    required public init() {
      guard let s = AAFieldKeySetCreate() else { fatalError("AAFieldKeySetCreate: sem memória") }
      super.init(object: s, owned: true)
    }

    /// Lista de chaves de 3 letras separadas por vírgula ("TYP,PAT,DAT"); minúsculas viram maiúsculas.
    public init?(_ s: String) {
      guard let k = s.withCString({ AAFieldKeySetCreateWithString($0) }) else { return nil }
      super.init(object: k, owned: true)
    }

    public init(copying s: ArchiveHeader.FieldKeySet) {
      guard let k = AAFieldKeySetClone(s.aaObject) else { fatalError("AAFieldKeySetClone: sem memória") }
      super.init(object: k, owned: true)
    }

    public static var defaultForArchive: ArchiveHeader.FieldKeySet {
      FieldKeySet("CLC,HLC,GID,UID,MOD,FLG,LNK,BTM,CTM,MTM,TYP,DAT,PAT,DEV")!
    }

    public static var defaultForManifest: ArchiveHeader.FieldKeySet {
      FieldKeySet("SH1,CLC,HLC,GID,UID,MOD,FLG,LNK,BTM,CTM,MTM,TYP,CKS,PAT,DEV,SIZ,DUZ")!
    }

    deinit {}
  }
}

extension ArchiveHeader.FieldKeySet: CustomStringConvertible, RandomAccessCollection, SetAlgebra {
  public typealias Index = Int
  public typealias Element = ArchiveHeader.FieldKey

  @discardableResult
  final public func insert(_ newMember: __owned ArchiveHeader.FieldKey) -> (inserted: Bool, memberAfterInsert: ArchiveHeader.FieldKey) {
    if contains(newMember) { return (false, newMember) }
    precondition(AAFieldKeySetInsertKey(aaObject, newMember._aaKey) == 0, "chave inválida: \(newMember)")
    return (true, newMember)
  }

  @discardableResult
  final public func remove(_ member: ArchiveHeader.FieldKey) -> ArchiveHeader.FieldKey? {
    guard contains(member) else { return nil }
    _ = AAFieldKeySetRemoveKey(aaObject, member._aaKey)
    return member
  }

  @discardableResult
  final public func update(with newMember: __owned ArchiveHeader.FieldKey) -> ArchiveHeader.FieldKey? {
    if contains(newMember) { return newMember }
    insert(newMember)
    return nil
  }

  final public func formUnion(_ other: ArchiveHeader.FieldKeySet) { _ = AAFieldKeySetInsertKeySet(aaObject, other.aaObject) }

  final public func formIntersection(_ other: ArchiveHeader.FieldKeySet) { _ = AAFieldKeySetSelectKeySet(aaObject, other.aaObject) }

  final public func formSymmetricDifference(_ other: __owned ArchiveHeader.FieldKeySet) {
    let common = intersection(other)
    formUnion(other)
    _ = AAFieldKeySetRemoveKeySet(aaObject, common.aaObject)
  }

  final public func union(_ other: ArchiveHeader.FieldKeySet) -> ArchiveHeader.FieldKeySet {
    let r = ArchiveHeader.FieldKeySet(copying: self)
    r.formUnion(other)
    return r
  }

  final public func intersection(_ other: ArchiveHeader.FieldKeySet) -> ArchiveHeader.FieldKeySet {
    let r = ArchiveHeader.FieldKeySet(copying: self)
    r.formIntersection(other)
    return r
  }

  final public __consuming func symmetricDifference(_ other: __owned ArchiveHeader.FieldKeySet) -> ArchiveHeader.FieldKeySet {
    let r = ArchiveHeader.FieldKeySet(copying: self)
    r.formSymmetricDifference(other)
    return r
  }

  final public var isEmpty: Bool { AAFieldKeySetGetKeyCount(aaObject) == 0 }
  final public var startIndex: Int { 0 }
  final public var endIndex: Int { Int(AAFieldKeySetGetKeyCount(aaObject)) }

  final public subscript(i: Int) -> ArchiveHeader.FieldKey {
    precondition(i >= 0 && i < endIndex, "índice fora do conjunto de chaves")
    return ArchiveHeader.FieldKey(_aaRaw: AAFieldKeySetGetKey(aaObject, UInt32(i)).ikey)
  }

  final public func contains(_ member: ArchiveHeader.FieldKey) -> Bool { AAFieldKeySetContainsKey(aaObject, member._aaKey) > 0 }

  public static func == (lhs: ArchiveHeader.FieldKeySet, rhs: ArchiveHeader.FieldKeySet) -> Bool {
    lhs.count == rhs.count && zip(lhs, rhs).allSatisfy { $0 == $1 }   // os dois em ordem crescente de chave
  }

  final public var description: String {
    let n = endIndex
    if n == 0 { return "" }
    var buf = [CChar](repeating: 0, count: n * 4)
    _ = buf.withUnsafeMutableBufferPointer { AAFieldKeySetSerialize(aaObject, $0.count, $0.baseAddress!) }
    return String(cString: buf)
  }

  public typealias ArrayLiteralElement = ArchiveHeader.FieldKeySet.Element
  public typealias Indices = Range<ArchiveHeader.FieldKeySet.Index>
  public typealias Iterator = IndexingIterator<ArchiveHeader.FieldKeySet>
  public typealias SubSequence = Slice<ArchiveHeader.FieldKeySet>
}

// MARK: - EntryXATBlob

extension ArchiveHeader {
  public class EntryXATBlob: _AAObjectWrapper<_AAEntryXATBlobTraits>, _AAEncodableProtocol {
    public struct ExtendedAttribute: CustomStringConvertible, Equatable, Hashable {
      internal var key: String
      internal var data: ContiguousArray<UInt8>

      public var description: String {
        "key: \(key), data:" + data.map { b -> String in
          let h = String(b, radix: 16)
          return " 0x" + (h.count < 2 ? "0" + h : h)
        }.joined()
      }

      public init(key: String, data: ContiguousArray<UInt8>) {
        self.key = key
        self.data = data
      }

      public static func == (a: ArchiveHeader.EntryXATBlob.ExtendedAttribute, b: ArchiveHeader.EntryXATBlob.ExtendedAttribute) -> Bool {
        a.key == b.key && a.data == b.data
      }

      public func hash(into hasher: inout Hasher) {
        hasher.combine(key)
        hasher.combine(data.count)
        for b in data { hasher.combine(b) }
      }

      public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
      }
    }

    required public init() {
      guard let x = AAEntryXATBlobCreate() else { fatalError("AAEntryXATBlobCreate: sem memória") }
      super.init(object: x, owned: true)
    }

    internal init(_aaWrapping x: OpaquePointer, owned: Bool) {
      super.init(object: x, owned: owned)
    }

    public init?(directory: FilePath, path: FilePath, flags: ArchiveFlags) {
      let x = _aaWithPath(directory) { d in
        _aaWithPath(path) { p in AAEntryXATBlobCreateWithPath(d, p, flags.rawValue) }
      }
      guard let x else { return nil }
      super.init(object: x, owned: true)
    }

    public func apply(directory: FilePath, path: FilePath, flags: ArchiveFlags = []) throws {
      let r = _aaWithPath(directory) { d in
        _aaWithPath(path) { p in AAEntryXATBlobApplyToPath(aaObject, d, p, flags.rawValue) }
      }
      if r < 0 { throw ArchiveError.ioError }
    }

    required public init?(withAAEncodedData data: UnsafeBufferPointer<UInt8>) {
      guard let x = AAEntryXATBlobCreateWithEncodedData(data.baseAddress, data.count) else { return nil }
      super.init(object: x, owned: true)
    }

    public func withAAEncodedData<R>(_ body: (UnsafeBufferPointer<UInt8>) throws -> R) rethrows -> R {
      let n = AAEntryXATBlobGetEncodedSize(aaObject)
      let p = AAEntryXATBlobGetEncodedData(aaObject)
      return try body(UnsafeBufferPointer(start: p, count: p == nil ? 0 : n))
    }

    deinit {}
  }
}

extension ArchiveHeader.EntryXATBlob: RandomAccessCollection, MutableCollection {
  public var startIndex: Int { 0 }
  public var endIndex: Int { Int(AAEntryXATBlobGetEntryCount(aaObject)) }

  public subscript(i: Int) -> ArchiveHeader.EntryXATBlob.ExtendedAttribute {
    get {
      precondition(i >= 0 && i < endIndex, "índice fora do blob XAT")
      let x = aaObject
      var kn = 0, dn = 0
      _ = AAEntryXATBlobGetEntry(x, UInt32(i), 0, nil, &kn, 0, nil, &dn)
      var k = [CChar](repeating: 0, count: kn + 1)
      var d = ContiguousArray<UInt8>(repeating: 0, count: dn)
      _ = k.withUnsafeMutableBufferPointer { kb in
        d.withUnsafeMutableBufferPointer { db in
          AAEntryXATBlobGetEntry(x, UInt32(i), kb.count, kb.baseAddress, nil, db.count, db.baseAddress, nil)
        }
      }
      return ExtendedAttribute(key: String(cString: k), data: d)
    }
    set {
      precondition(i >= 0 && i < endIndex, "índice fora do blob XAT")
      let r = newValue.key.withCString { k in
        newValue.data.withUnsafeBufferPointer { AAEntryXATBlobSetEntry(aaObject, UInt32(i), k, $0.baseAddress, $0.count) }
      }
      precondition(r == 0, "atributo estendido inválido")
    }
  }

  public func removeAll() { _ = AAEntryXATBlobClear(aaObject) }

  public func remove(at i: Int) -> ArchiveHeader.EntryXATBlob.ExtendedAttribute {
    let e = self[i]
    _ = AAEntryXATBlobRemoveEntry(aaObject, UInt32(i))
    return e
  }

  public func append(_ newElement: ArchiveHeader.EntryXATBlob.ExtendedAttribute) {
    let r = newElement.key.withCString { k in
      newElement.data.withUnsafeBufferPointer { AAEntryXATBlobAppendEntry(aaObject, k, $0.baseAddress, $0.count) }
    }
    precondition(r == 0, "atributo estendido inválido")
  }

  public typealias Element = ArchiveHeader.EntryXATBlob.ExtendedAttribute
  public typealias Index = Int
  public typealias Indices = Range<Int>
  public typealias Iterator = IndexingIterator<ArchiveHeader.EntryXATBlob>
  public typealias SubSequence = Slice<ArchiveHeader.EntryXATBlob>
}
