// mOS — overlay Swift do Network.framework: NWTXTRecord, o registro TXT do DNS-SD (RFC 6763 §6: sequência de
// strings com prefixo de tamanho, cada uma "chave", "chave=" ou "chave=valor"). O valor é Swift puro; a ida e a volta
// para nw_txt_record_t usam nw_txt_record_create_with_bytes / nw_txt_record_access_bytes do libSystem.
import Foundation

public struct NWTXTRecord: Sendable {
    public enum Entry: Hashable, CustomDebugStringConvertible, Sendable {
        /// chave sem "=" (atributo booleano)
        case none
        /// "chave=" sem valor
        case empty
        case string(String)
        case data(Data)

        public var data: Data? {
            switch self {
            case .none: return nil
            case .empty: return Data()
            case .string(let s): return Data(s.utf8)
            case .data(let d): return d
            }
        }

        public init(_ data: Data?) {
            guard let data else { self = .none; return }
            if data.isEmpty { self = .empty; return }
            if let s = String(data: data, encoding: .utf8) { self = .string(s) } else { self = .data(data) }
        }

        public func hash(into hasher: inout Hasher) {
            switch self {
            case .none: hasher.combine(0)
            case .empty: hasher.combine(1)
            case .string(let s): hasher.combine(2); hasher.combine(s)
            case .data(let d): hasher.combine(3); hasher.combine(d)
            }
        }

        public static func == (lhs: NWTXTRecord.Entry, rhs: NWTXTRecord.Entry) -> Bool {
            switch (lhs, rhs) {
            case (.none, .none), (.empty, .empty): return true
            case (.string(let a), .string(let b)): return a == b
            case (.data(let a), .data(let b)): return a == b
            case (.string(let a), .data(let b)), (.data(let b), .string(let a)): return Data(a.utf8) == b
            default: return false
            }
        }

        public var debugDescription: String {
            switch self {
            case .none: return "none"
            case .empty: return "empty"
            case .string(let s): return "\"\(s)\""
            case .data(let d): return "\(d.count) bytes"
            }
        }
    }

    /// as entradas na ordem do registro (a chave é comparada sem diferenciar maiúsculas, RFC 6763 §6.4)
    internal var _items: [(key: String, value: Entry)] = []

    internal func _find(_ key: String) -> Int? {
        let k = key.lowercased()
        return _items.firstIndex { $0.key.lowercased() == k }
    }

    public init(_ dictionary: [String: String] = [:]) {
        for k in dictionary.keys.sorted() { setEntry(.string(dictionary[k]!), for: k) }
    }

    public init(_ dataDictionary: [String: Data]) {
        for k in dataDictionary.keys.sorted() { setEntry(Entry(dataDictionary[k]!), for: k) }
    }

    public init(_ entryDictionary: [String: NWTXTRecord.Entry]) {
        for k in entryDictionary.keys.sorted() { setEntry(entryDictionary[k]!, for: k) }
    }

    /// lê o formato de fio; strings vazias ou sem chave são ignoradas, a primeira ocorrência de uma chave vale
    public init(_ data: Data) {
        let b = [UInt8](data)
        var i = 0
        while i < b.count {
            let n = Int(b[i])
            i += 1
            guard i + n <= b.count else { break }
            let s = b[i..<(i + n)]
            i += n
            if s.isEmpty { continue }
            let key: String
            let entry: Entry
            if let eq = s.firstIndex(of: UInt8(ascii: "=")) {
                key = String(decoding: s[s.startIndex..<eq], as: UTF8.self)
                let v = Data(s[(eq + 1)...])
                entry = v.isEmpty ? .empty : Entry(v)
            } else {
                key = String(decoding: s, as: UTF8.self)
                entry = .none
            }
            if key.isEmpty || _find(key) != nil { continue }
            _items.append((key: key, value: entry))
        }
    }

    internal init(_nw t: nw_txt_record_t) {
        var bytes = Data()
        _ = nw_txt_record_access_bytes(t) { p, n in
            bytes = Data(bytes: p, count: n)
            return true
        }
        self.init(bytes)
    }

    /// nw_txt_record_t (+1) com os mesmos bytes
    internal var _nwObject: nw_txt_record_t? {
        let d = [UInt8](data)
        return d.withUnsafeBufferPointer { nw_txt_record_create_with_bytes($0.baseAddress ?? UnsafePointer(bitPattern: 1)!, $0.count) }
    }

    @discardableResult
    public mutating func removeEntry(key: String) -> Bool {
        guard let i = _find(key) else { return false }
        _items.remove(at: i)
        return true
    }

    public func getEntry(for key: String) -> NWTXTRecord.Entry? {
        _find(key).map { _items[$0].value }
    }

    public var entries: [String: NWTXTRecord.Entry] {
        var d: [String: Entry] = [:]
        for it in _items { d[it.key] = it.value }
        return d
    }

    public var data: Data {
        var out = Data()
        for it in _items {
            var s = [UInt8](it.key.utf8)
            switch it.value {
            case .none: break
            case .empty: s.append(UInt8(ascii: "="))
            case .string(let v): s.append(UInt8(ascii: "=")); s += [UInt8](v.utf8)
            case .data(let v): s.append(UInt8(ascii: "=")); s += [UInt8](v)
            }
            if s.count > 255 { s = Array(s[0..<255]) }
            out.append(UInt8(s.count))
            out.append(contentsOf: s)
        }
        return out
    }

    /// a chave tem de ser ASCII imprimível, sem "=", e caber numa string de 255 bytes com o valor
    @discardableResult
    public mutating func setEntry(_ entry: NWTXTRecord.Entry, for key: String) -> Bool {
        guard !key.isEmpty, key.utf8.allSatisfy({ $0 >= 0x20 && $0 <= 0x7e && $0 != UInt8(ascii: "=") }) else { return false }
        let vlen = entry.data?.count ?? -1
        guard key.utf8.count + vlen + 1 <= 255 else { return false }
        if let i = _find(key) {
            _items[i] = (key: key, value: entry)
        } else {
            _items.append((key: key, value: entry))
        }
        return true
    }

    public subscript(key: String) -> String? {
        get {
            guard let e = getEntry(for: key) else { return nil }
            switch e {
            case .none, .empty: return ""
            case .string(let s): return s
            case .data(let d): return String(data: d, encoding: .utf8)
            }
        }
        set {
            if let v = newValue { setEntry(.string(v), for: key) } else { removeEntry(key: key) }
        }
    }

    public var dictionary: [String: String] {
        var d: [String: String] = [:]
        for it in _items {
            switch it.value {
            case .none, .empty: d[it.key] = ""
            case .string(let s): d[it.key] = s
            case .data(let v): if let s = String(data: v, encoding: .utf8) { d[it.key] = s }
            }
        }
        return d
    }

    public var dataDictionary: [String: Data] {
        var d: [String: Data] = [:]
        for it in _items { d[it.key] = it.value.data ?? Data() }
        return d
    }
}

extension NWTXTRecord: Equatable {
    public static func == (lhs: NWTXTRecord, rhs: NWTXTRecord) -> Bool {
        lhs.entries == rhs.entries
    }
}

extension NWTXTRecord: Collection {
    public typealias Element = (key: String, value: NWTXTRecord.Entry)

    public subscript(position: NWTXTRecord.Index) -> NWTXTRecord.Element { _items[position._i] }

    public struct Index: Comparable {
        internal let _i: Int
        public static func == (lhs: NWTXTRecord.Index, rhs: NWTXTRecord.Index) -> Bool { lhs._i == rhs._i }
        public static func < (lhs: NWTXTRecord.Index, rhs: NWTXTRecord.Index) -> Bool { lhs._i < rhs._i }
    }

    public var startIndex: NWTXTRecord.Index { Index(_i: 0) }
    public var endIndex: NWTXTRecord.Index { Index(_i: _items.count) }
    public func index(after i: NWTXTRecord.Index) -> NWTXTRecord.Index { Index(_i: i._i + 1) }

    public typealias Indices = DefaultIndices<NWTXTRecord>
    public typealias Iterator = IndexingIterator<NWTXTRecord>
    public typealias SubSequence = Slice<NWTXTRecord>
}

extension NWTXTRecord: CustomDebugStringConvertible {
    public var debugDescription: String {
        "[" + _items.map { "\($0.key)=\($0.value.debugDescription)" }.joined(separator: ", ") + "]"
    }
}
