// mOS — overlay Swift do TabularData: as colunas. Column (com o bloco de PackedOptionalsStorage e cópia na escrita),
// ColumnSlice (faixa contígua de uma coluna, com os índices da base), DiscontiguousColumnSlice (faixas de uma coluna,
// com os índices da base), FilledColumn (vista que troca nil por um valor), os protótipos e as colunas apagadas de
// tipo AnyColumn e AnyColumnSlice. A AnyColumnSlice é de acesso aleatório: as posições dela começam no primeiro índice
// da base e seguem sem buracos (numa fatia contígua elas são os próprios índices da base).
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - Column

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct Column<WrappedElement>: OptionalColumnProtocol {
    public typealias Element = WrappedElement?

    public var name: String
    internal var _storage: PackedOptionalsStorage<WrappedElement>

    public var count: Int { _storage.count }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public var missingCount: Int { _storage.nilCount }

    public var wrappedElementType: any Any.Type { WrappedElement.self }

    public var prototype: any AnyColumnPrototype { _TDColumnPrototype<WrappedElement>(name: name) }

    public init(name: String, capacity: Int) {
        self.name = name
        _storage = PackedOptionalsStorage<WrappedElement>(capacity: Swift.max(0, capacity))
    }

    public init(_ id: ColumnID<WrappedElement>, capacity: Int) {
        self.init(name: id.name, capacity: capacity)
    }

    public init<S>(name: String, contents: S) where S: Sequence, S.Element == WrappedElement? {
        self.init(name: name, capacity: contents.underestimatedCount)
        for v in contents { _appendOptional(v) }
    }

    public init<S>(name: String, contents: S) where WrappedElement == S.Element, S: Sequence {
        self.init(name: name, capacity: contents.underestimatedCount)
        for v in contents { _appendOptional(v) }
    }

    public init<S>(_ id: ColumnID<S.Element>, contents: S) where S: Sequence, S.Element == WrappedElement? {
        self.init(name: id.name, capacity: contents.underestimatedCount)
        for v in contents { _appendOptional(v) }
    }

    public init<S>(_ id: ColumnID<S.Element>, contents: S) where WrappedElement == S.Element, S: Sequence {
        self.init(name: id.name, capacity: contents.underestimatedCount)
        for v in contents { _appendOptional(v) }
    }

    public init(_ slice: ColumnSlice<WrappedElement>) {
        self.init(name: slice.name, capacity: slice.count)
        for i in slice.startIndex..<slice.endIndex { _appendOptional(slice.slice.base[i]) }
    }

    // ---- mutação interna (cópia na escrita)

    /// garante que o bloco é só desta coluna e cabe `minimumCapacity` elementos
    internal mutating func _reserve(_ minimumCapacity: Int, forAppend: Bool) {
        if !isKnownUniquelyReferenced(&_storage) {
            _storage = _storage.createNew(minimumCapacity: Swift.max(minimumCapacity, _storage.count),
                                          growForAppend: forAppend)
        } else if minimumCapacity > _storage.capacity {
            _storage.grow(minimumCapacity: minimumCapacity, growForAppend: forAppend)
        }
    }

    internal mutating func _makeUnique() {
        _reserve(_storage.count, forAppend: false)
    }

    internal mutating func _appendOptional(_ v: WrappedElement?) {
        _reserve(_storage.count + 1, forAppend: true)
        _storage.append(v)
    }

    internal mutating func _insertOptional(_ v: WrappedElement?, at index: Int) {
        precondition(index >= 0 && index <= count, "Column: posição \(index) fora da coluna")
        _reserve(_storage.count + 1, forAppend: true)
        _storage.buffer.replaceSubrange(index..<index, with: CollectionOfOne(v))
    }

    internal mutating func _replace(_ bounds: Range<Int>, with values: [WrappedElement?]) {
        precondition(bounds.lowerBound >= 0 && bounds.upperBound <= count, "Column: faixa fora da coluna")
        _reserve(count - bounds.count + values.count, forAppend: false)
        _storage.buffer.replaceSubrange(bounds, with: values)
    }

    /// nova coluna com os elementos nas posições dadas (-1 = nil)
    internal func _gather(_ indices: [Int]) -> Column<WrappedElement> {
        var c = Column<WrappedElement>(name: name, capacity: indices.count)
        let b = _storage.buffer
        for i in indices { c._storage.append(i < 0 ? nil : b[i]) }
        return c
    }

    // ---- API pública

    public mutating func append(_ element: Column<WrappedElement>.Element) {
        _appendOptional(element)
    }

    public mutating func append(_ element: WrappedElement) {
        _appendOptional(element)
    }

    public mutating func append<S>(contentsOf sequence: S) where S: Sequence, S.Element == WrappedElement? {
        for v in sequence { _appendOptional(v) }
    }

    public mutating func append<S>(contentsOf sequence: S) where WrappedElement == S.Element, S: Sequence {
        for v in sequence { _appendOptional(v) }
    }

    public mutating func remove(at index: Int) {
        precondition(index >= 0 && index < count, "Column: posição \(index) fora da coluna")
        _makeUnique()
        _storage.buffer.replaceSubrange(index..<(index + 1), with: EmptyCollection<WrappedElement?>())
    }

    public func map<T>(_ transform: (Column<WrappedElement>.Element) throws -> T?) rethrows -> Column<T> {
        var out = Column<T>(name: name, capacity: count)
        let b = _storage.buffer
        for i in 0..<count { out._storage.append(try transform(b[i])) }
        return out
    }

    public func mapNonNil<T>(_ transform: (WrappedElement) throws -> T?) rethrows -> Column<T> {
        var out = Column<T>(name: name, capacity: count)
        let b = _storage.buffer
        for i in 0..<count {
            if let v = b[i] { out._storage.append(try transform(v)) } else { out._storage.append(nil) }
        }
        return out
    }

    public mutating func transform(_ transform: (Column<WrappedElement>.Element) throws -> Column<WrappedElement>.Element) rethrows {
        _makeUnique()
        let b = _storage.buffer
        for i in 0..<count { b[i] = try transform(b[i]) }
    }

    public mutating func transform(_ transform: (WrappedElement) throws -> WrappedElement) rethrows {
        _makeUnique()
        let b = _storage.buffer
        for i in 0..<count {
            if let v = b[i] { b[i] = try transform(v) }
        }
    }

    public func filter(_ isIncluded: (Column<WrappedElement>.Element) throws -> Bool) rethrows -> DiscontiguousColumnSlice<WrappedElement> {
        var keep: [Int] = []
        let b = _storage.buffer
        for i in 0..<count {
            if try isIncluded(b[i]) { keep.append(i) }
        }
        return DiscontiguousColumnSlice(column: self, ranges: _tdRanges(fromSorted: keep))
    }

    public func eraseToAnyColumn() -> AnyColumn {
        AnyColumn(_column: self)
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Index = Int
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = Range<Int>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<Column<WrappedElement>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = ColumnSlice<WrappedElement>
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: RandomAccessCollection, MutableCollection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { count }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }

    public subscript(position: Int) -> Column<WrappedElement>.Element {
        get {
            precondition(position >= 0 && position < count, "Column: posição \(position) fora da coluna")
            return _storage.buffer[position]
        }
        set {
            precondition(position >= 0 && position < count, "Column: posição \(position) fora da coluna")
            _makeUnique()
            _storage.buffer[position] = newValue
        }
    }

    @usableFromInline
    internal func isNil(at index: Int) -> Bool {
        _storage.buffer.isNil(at: index)
    }

    public subscript(bounds: Range<Int>) -> ColumnSlice<WrappedElement> {
        get {
            precondition(bounds.lowerBound >= 0 && bounds.upperBound <= count, "Column: faixa fora da coluna")
            return ColumnSlice(base: self, bounds: bounds)
        }
        set {
            var vals: [WrappedElement?] = []
            vals.reserveCapacity(newValue.count)
            for i in newValue.startIndex..<newValue.endIndex { vals.append(newValue[i]) }
            if vals.count == bounds.count {
                _makeUnique()
                let b = _storage.buffer
                var k = bounds.lowerBound
                for v in vals {
                    b[k] = v
                    k += 1
                }
            } else {
                _replace(bounds, with: vals)
            }
        }
    }

    public subscript<R>(range: R) -> ColumnSlice<WrappedElement> where R: RangeExpression, R.Bound == Int {
        get { self[range.relative(to: self)] }
        set { self[range.relative(to: self)] = newValue }
    }

    public subscript<C>(mask: C) -> DiscontiguousColumnSlice<WrappedElement> where C: Collection, C.Element == Bool {
        var keep: [Int] = []
        var i = 0
        for m in mask {
            if i >= count { break }
            if m { keep.append(i) }
            i += 1
        }
        return DiscontiguousColumnSlice(column: self, ranges: _tdRanges(fromSorted: keep))
    }

    /// o bloco guarda os elementos sem o Optional de cada um: não há um armazenamento contíguo de Optional
    public func withContiguousStorageIfAvailable<R>(_ body: (UnsafeBufferPointer<WrappedElement?>) throws -> R) rethrows -> R? {
        nil
    }

    public mutating func withContiguousMutableStorageIfAvailable<R>(_ body: (inout UnsafeMutableBufferPointer<WrappedElement?>) throws -> R) rethrows -> R? {
        nil
    }

    /// os elementos sem Optional, quando a coluna não tem nil (com nil, `body` não é chamado e o resultado é nil)
    @available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
    public func withContiguousStorageIfAvailable<R>(_ body: (UnsafeBufferPointer<WrappedElement>) throws -> R) rethrows -> R? {
        if _storage.nilCount != 0 { return nil }
        let b = _storage.buffer
        return try body(UnsafeBufferPointer(start: b.firstElementAddress, count: b.count))
    }

    @available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
    public mutating func withContiguousMutableStorageIfAvailable<R>(_ body: (inout UnsafeMutableBufferPointer<WrappedElement>) throws -> R) rethrows -> R? {
        if _storage.nilCount != 0 { return nil }
        _makeUnique()
        let b = _storage.buffer
        var p = UnsafeMutableBufferPointer(start: b.firstElementAddress, count: b.count)
        return try body(&p)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: Equatable where WrappedElement: Equatable {
    public static func == (a: Column<WrappedElement>, b: Column<WrappedElement>) -> Bool {
        guard a.name == b.name, a.count == b.count else { return false }
        let x = a._storage.buffer
        let y = b._storage.buffer
        for i in 0..<a.count where x[i] != y[i] { return false }
        return true
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: Hashable where WrappedElement: Hashable {
    /// os elementos distintos (a primeira ocorrência de cada valor, nil incluído)
    public func distinct() -> DiscontiguousColumnSlice<WrappedElement> {
        var seen = Set<WrappedElement?>()
        var keep: [Int] = []
        let b = _storage.buffer
        for i in 0..<count where seen.insert(b[i]).inserted { keep.append(i) }
        return DiscontiguousColumnSlice(column: self, ranges: _tdRanges(fromSorted: keep))
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(count)
        let b = _storage.buffer
        for i in 0..<count { hasher.combine(b[i]) }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: Encodable where WrappedElement: Encodable {
    /// formato: {"name": ..., "contents": [valor ou null, ...]}
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _TDColumnCodingKeys.self)
        try c.encode(name, forKey: .name)
        var arr = c.nestedUnkeyedContainer(forKey: .contents)
        let b = _storage.buffer
        for i in 0..<count {
            if let v = b[i] { try arr.encode(v) } else { try arr.encodeNil() }
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: Decodable where WrappedElement: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _TDColumnCodingKeys.self)
        let n = try c.decode(String.self, forKey: .name)
        var arr = try c.nestedUnkeyedContainer(forKey: .contents)
        self.init(name: n, capacity: arr.count ?? 0)
        while !arr.isAtEnd {
            if try arr.decodeNil() { _appendOptional(nil) } else { _appendOptional(try arr.decode(WrappedElement.self)) }
        }
    }
}

internal enum _TDColumnCodingKeys: String, CodingKey {
    case name
    case contents
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: @unchecked Sendable where WrappedElement: Sendable {}

// MARK: - protótipo

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal struct _TDColumnPrototype<T>: AnyColumnPrototype {
    var name: String
    func makeColumn(capacity: Int) -> AnyColumn {
        Column<T>(name: name, capacity: capacity).eraseToAnyColumn()
    }
}

// MARK: - ColumnSlice

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct ColumnSlice<WrappedElement>: OptionalColumnProtocol {
    public typealias Element = WrappedElement?
    public typealias Index = Int

    @usableFromInline
    internal var slice: Slice<Column<WrappedElement>>

    public var name: String {
        get { slice.base.name }
        set {
            var b = slice.base
            b.name = newValue
            slice = Slice(base: b, bounds: slice.startIndex..<slice.endIndex)
        }
    }

    public var wrappedElementType: any Any.Type { WrappedElement.self }

    public var prototype: any AnyColumnPrototype { _TDColumnPrototype<WrappedElement>(name: name) }

    @usableFromInline
    internal init(_ slice: Slice<Column<WrappedElement>>) {
        self.slice = slice
    }

    @usableFromInline
    internal init(base: Column<WrappedElement>, bounds: Range<Int>) {
        self.slice = Slice(base: base, bounds: bounds)
    }

    public init(_ column: Column<WrappedElement>) {
        self.init(base: column, bounds: 0..<column.count)
    }

    public func map<T>(_ transform: (ColumnSlice<WrappedElement>.Element) throws -> T?) rethrows -> Column<T> {
        var out = Column<T>(name: name, capacity: count)
        for i in startIndex..<endIndex { out._appendOptional(try transform(slice.base[i])) }
        return out
    }

    public func filter(_ isIncluded: (ColumnSlice<WrappedElement>.Element) throws -> Bool) rethrows -> DiscontiguousColumnSlice<WrappedElement> {
        var keep: [Int] = []
        for i in startIndex..<endIndex {
            if try isIncluded(slice.base[i]) { keep.append(i) }
        }
        return DiscontiguousColumnSlice(column: slice.base, ranges: _tdRanges(fromSorted: keep))
    }

    public func eraseToAnyColumn() -> AnyColumnSlice {
        AnyColumnSlice(_slice: DiscontiguousColumnSlice(column: slice.base, ranges: [startIndex..<endIndex]))
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = Range<ColumnSlice<WrappedElement>.Index>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<ColumnSlice<WrappedElement>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = ColumnSlice<WrappedElement>
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice: @unchecked Sendable where WrappedElement: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice: RandomAccessCollection, MutableCollection {
    public var startIndex: Int { slice.startIndex }
    public var endIndex: Int { slice.endIndex }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }
    public var count: Int { slice.endIndex - slice.startIndex }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public var missingCount: Int {
        var n = 0
        for i in startIndex..<endIndex where slice.base.isNil(at: i) { n += 1 }
        return n
    }

    public subscript(position: Int) -> ColumnSlice<WrappedElement>.Element {
        get {
            precondition(position >= startIndex && position < endIndex, "ColumnSlice: posição fora da fatia")
            return slice.base[position]
        }
        set {
            precondition(position >= startIndex && position < endIndex, "ColumnSlice: posição fora da fatia")
            slice[position] = newValue
        }
    }

    public func isNil(at index: Int) -> Bool {
        slice.base.isNil(at: index)
    }

    public subscript(range: Range<Int>) -> ColumnSlice<WrappedElement> {
        get {
            precondition(range.lowerBound >= startIndex && range.upperBound <= endIndex, "ColumnSlice: faixa fora da fatia")
            return ColumnSlice(base: slice.base, bounds: range)
        }
        set {
            precondition(range.count == newValue.count, "ColumnSlice: a fatia nova tem outro tamanho")
            var k = newValue.startIndex
            for i in range {
                slice[i] = newValue[k]
                k += 1
            }
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice: Equatable where WrappedElement: Equatable {
    public static func == (lhs: ColumnSlice<WrappedElement>, rhs: ColumnSlice<WrappedElement>) -> Bool {
        guard lhs.name == rhs.name, lhs.count == rhs.count else { return false }
        var j = rhs.startIndex
        for i in lhs.startIndex..<lhs.endIndex {
            if lhs[i] != rhs[j] { return false }
            j += 1
        }
        return true
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice: Hashable where WrappedElement: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(count)
        for i in startIndex..<endIndex { hasher.combine(self[i]) }
    }

    public func distinct() -> DiscontiguousColumnSlice<WrappedElement> {
        var seen = Set<WrappedElement?>()
        var keep: [Int] = []
        for i in startIndex..<endIndex where seen.insert(self[i]).inserted { keep.append(i) }
        return DiscontiguousColumnSlice(column: slice.base, ranges: _tdRanges(fromSorted: keep))
    }
}

// MARK: - DiscontiguousColumnSlice

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct DiscontiguousColumnSlice<WrappedElement>: OptionalColumnProtocol {
    public typealias Element = WrappedElement?
    public typealias Index = Int

    internal var _column: Column<WrappedElement>
    internal var _ranges: [Range<Int>]

    public var name: String {
        get { _column.name }
        set { _column.name = newValue }
    }

    public var wrappedElementType: any Any.Type { WrappedElement.self }

    public var prototype: any AnyColumnPrototype { _TDColumnPrototype<WrappedElement>(name: name) }

    public init(_ column: Column<WrappedElement>) {
        _column = column
        _ranges = column.count > 0 ? [0..<column.count] : []
    }

    public init(column: Column<WrappedElement>, ranges: [Range<Int>]) {
        _column = column
        _ranges = _tdClamp(_tdNormalize(ranges), to: 0..<column.count)
    }

    public func map<T>(_ transform: (DiscontiguousColumnSlice<WrappedElement>.Element) throws -> T?) rethrows -> Column<T> {
        var out = Column<T>(name: name, capacity: count)
        for r in _ranges {
            for i in r { out._appendOptional(try transform(_column[i])) }
        }
        return out
    }

    public func filter(_ isIncluded: (DiscontiguousColumnSlice<WrappedElement>.Element) throws -> Bool) rethrows -> DiscontiguousColumnSlice<WrappedElement> {
        var keep: [Int] = []
        for r in _ranges {
            for i in r {
                if try isIncluded(_column[i]) { keep.append(i) }
            }
        }
        return DiscontiguousColumnSlice(column: _column, ranges: _tdRanges(fromSorted: keep))
    }

    public func eraseToAnyColumn() -> AnyColumnSlice {
        AnyColumnSlice(_slice: self)
    }

    /// os elementos em ordem, sem a vista
    internal var _values: [WrappedElement?] {
        var out: [WrappedElement?] = []
        out.reserveCapacity(count)
        for r in _ranges {
            for i in r { out.append(_column[i]) }
        }
        return out
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice: @unchecked Sendable where WrappedElement: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice: BidirectionalCollection, MutableCollection {
    public var startIndex: Int { _tdStart(_ranges) }
    public var endIndex: Int { _tdEnd(_ranges) }
    public func index(after i: Int) -> Int { _tdIndex(after: i, in: _ranges) }
    public func index(before i: Int) -> Int { _tdIndex(before: i, in: _ranges) }
    public var count: Int { _tdCount(_ranges) }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public var missingCount: Int {
        var n = 0
        for r in _ranges {
            for i in r where _column.isNil(at: i) { n += 1 }
        }
        return n
    }

    public subscript(position: Int) -> DiscontiguousColumnSlice<WrappedElement>.Element {
        get {
            precondition(_tdRangeIndex(_ranges, containing: position) != nil, "DiscontiguousColumnSlice: posição fora da fatia")
            return _column[position]
        }
        set {
            precondition(_tdRangeIndex(_ranges, containing: position) != nil, "DiscontiguousColumnSlice: posição fora da fatia")
            _column[position] = newValue
        }
    }

    public func isNil(at index: Int) -> Bool {
        _column.isNil(at: index)
    }

    public subscript(range: Range<Int>) -> DiscontiguousColumnSlice<WrappedElement> {
        get { DiscontiguousColumnSlice(column: _column, ranges: _tdClamp(_ranges, to: range)) }
        set {
            let dst = _tdIndices(_tdClamp(_ranges, to: range))
            precondition(dst.count == newValue.count, "DiscontiguousColumnSlice: a fatia nova tem outro tamanho")
            var k = 0
            for r in newValue._ranges {
                for j in r {
                    _column[dst[k]] = newValue._column[j]
                    k += 1
                }
            }
        }
    }

    public subscript<R>(range: R) -> DiscontiguousColumnSlice<WrappedElement> where R: RangeExpression, R.Bound == Int {
        get { self[range.relative(to: self)] }
        set { self[range.relative(to: self)] = newValue }
    }

    public subscript(range: UnboundedRange) -> DiscontiguousColumnSlice<WrappedElement> {
        get { self }
        set { self[startIndex..<endIndex] = newValue }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = DefaultIndices<DiscontiguousColumnSlice<WrappedElement>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<DiscontiguousColumnSlice<WrappedElement>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = DiscontiguousColumnSlice<WrappedElement>
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice: Equatable where WrappedElement: Equatable {
    public static func == (lhs: DiscontiguousColumnSlice<WrappedElement>, rhs: DiscontiguousColumnSlice<WrappedElement>) -> Bool {
        lhs.name == rhs.name && lhs._values == rhs._values
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice: Hashable where WrappedElement: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(_values)
    }

    public func distinct() -> DiscontiguousColumnSlice<WrappedElement> {
        var seen = Set<WrappedElement?>()
        var keep: [Int] = []
        for r in _ranges {
            for i in r where seen.insert(_column[i]).inserted { keep.append(i) }
        }
        return DiscontiguousColumnSlice(column: _column, ranges: _tdRanges(fromSorted: keep))
    }
}

// MARK: - FilledColumn

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct FilledColumn<Base>: ColumnProtocol where Base: OptionalColumnProtocol {
    public typealias Element = Base.WrappedElement
    public typealias WrappedElement = Base.WrappedElement

    @usableFromInline
    internal var base: Base
    @usableFromInline
    internal let defaultValue: Base.WrappedElement

    internal init(_base: Base, defaultValue: Base.WrappedElement) {
        self.base = _base
        self.defaultValue = defaultValue
    }

    public var name: String {
        get { base.name }
        set { base.name = newValue }
    }

    public var startIndex: Base.Index { base.startIndex }
    public var endIndex: Base.Index { base.endIndex }
    public func index(after i: Base.Index) -> Base.Index { base.index(after: i) }
    public func index(before i: Base.Index) -> Base.Index { base.index(before: i) }

    public subscript(position: Base.Index) -> Base.WrappedElement {
        base[position] ?? defaultValue
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Index = Base.Index
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = DefaultIndices<FilledColumn<Base>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<FilledColumn<Base>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = Slice<FilledColumn<Base>>

    /// os valores, com o padrão no lugar de nil
    internal var _values: [Base.WrappedElement] {
        var out: [Base.WrappedElement] = []
        var i = base.startIndex
        while i != base.endIndex {
            out.append(base[i] ?? defaultValue)
            i = base.index(after: i)
        }
        return out
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn: @unchecked Sendable where Base: Sendable, Base.WrappedElement: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol {
    public func filled(with value: Self.WrappedElement) -> FilledColumn<Self> {
        FilledColumn(_base: self, defaultValue: value)
    }
}

// MARK: - colunas apagadas de tipo (caixas internas)

/// a coluna tipada por trás de uma AnyColumn
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal protocol _TDAnyColumnBox {
    var name: String { get set }
    var count: Int { get }
    var missingCount: Int { get }
    var wrappedType: any Any.Type { get }
    var prototype: any AnyColumnPrototype { get }
    func isNil(at i: Int) -> Bool
    func value(at i: Int) -> Any?
    mutating func setValue(_ v: Any?, at i: Int)
    mutating func append(_ v: Any?)
    mutating func insert(_ v: Any?, at i: Int)
    mutating func remove(at i: Int)
    mutating func appendContents(of other: AnyColumn)
    mutating func appendContents(of other: AnyColumnSlice)
    func gather(_ indices: [Int]) -> AnyColumn
    func slice(_ ranges: [Range<Int>]) -> AnyColumnSlice
    func isEqual(to other: AnyColumn) -> Bool
    func grouping(_ frame: DataFrame.Slice) -> any RowGroupingProtocol
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal struct _TDColumnBox<T>: _TDAnyColumnBox {
    var column: Column<T>

    var name: String {
        get { column.name }
        set { column.name = newValue }
    }
    var count: Int { column.count }
    var missingCount: Int { column.missingCount }
    var wrappedType: any Any.Type { T.self }
    var prototype: any AnyColumnPrototype { column.prototype }
    func isNil(at i: Int) -> Bool { column.isNil(at: i) }
    func value(at i: Int) -> Any? {
        guard let v = column[i] else { return nil }
        return v as Any
    }
    mutating func setValue(_ v: Any?, at i: Int) {
        column[i] = _tdCast(v, T.self, column.name)
    }
    mutating func append(_ v: Any?) {
        column._appendOptional(_tdCast(v, T.self, column.name))
    }
    mutating func insert(_ v: Any?, at i: Int) {
        column._insertOptional(_tdCast(v, T.self, column.name), at: i)
    }
    mutating func remove(at i: Int) {
        column.remove(at: i)
    }
    mutating func appendContents(of other: AnyColumn) {
        let c = other.assumingType(T.self)
        for i in 0..<c.count { column._appendOptional(c[i]) }
    }
    mutating func appendContents(of other: AnyColumnSlice) {
        let s = other.assumingType(T.self)
        for r in s._ranges {
            for i in r { column._appendOptional(s._column[i]) }
        }
    }
    func gather(_ indices: [Int]) -> AnyColumn {
        AnyColumn(_column: column._gather(indices))
    }
    func slice(_ ranges: [Range<Int>]) -> AnyColumnSlice {
        AnyColumnSlice(_slice: DiscontiguousColumnSlice(column: column, ranges: ranges))
    }
    func isEqual(to other: AnyColumn) -> Bool {
        guard other.wrappedElementType == T.self, other.name == name, other.count == count else { return false }
        for i in 0..<count where !_tdEqual(value(at: i), other._box.value(at: i)) { return false }
        return true
    }
    func grouping(_ frame: DataFrame.Slice) -> any RowGroupingProtocol {
        if let h = T.self as? any Hashable.Type {
            return _tdOpenGrouping(h, frame, column.name)
        }
        // tipo que não é Hashable: agrupa pela descrição do valor
        return frame.grouped(by: column.name, transform: { (v: T?) -> String? in v.map { String(reflecting: $0) } })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdOpenGrouping<H: Hashable>(_ type: H.Type, _ frame: DataFrame.Slice, _ name: String) -> any RowGroupingProtocol {
    frame.grouped(by: ColumnID(name, H.self))
}

/// converte um Any? no tipo da coluna; outro tipo é erro de programação (como no TabularData do macOS)
internal func _tdCast<T>(_ v: Any?, _ type: T.Type, _ column: String) -> T? {
    guard let v = v else { return nil }
    if let t = v as? T { return t }
    preconditionFailure("TabularData: o valor \(v) (\(Swift.type(of: v))) não é do tipo \(T.self) da coluna '\(column)'")
}

/// a fatia tipada por trás de uma AnyColumnSlice
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal protocol _TDAnySliceBox {
    var name: String { get set }
    var count: Int { get }
    var missingCount: Int { get }
    var wrappedType: any Any.Type { get }
    var ranges: [Range<Int>] { get }
    func value(atBase i: Int) -> Any?
    mutating func setValue(_ v: Any?, atBase i: Int)
    func isNil(atBase i: Int) -> Bool
    func subslice(_ ranges: [Range<Int>]) -> AnyColumnSlice
    func distinctSlice() -> AnyColumnSlice
    func categorical() -> AnyCategoricalSummary
    func toColumn() -> AnyColumn
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal struct _TDSliceBox<T>: _TDAnySliceBox {
    var slice: DiscontiguousColumnSlice<T>

    var name: String {
        get { slice.name }
        set { slice.name = newValue }
    }
    var count: Int { slice.count }
    var missingCount: Int { slice.missingCount }
    var wrappedType: any Any.Type { T.self }
    var ranges: [Range<Int>] { slice._ranges }
    func value(atBase i: Int) -> Any? {
        guard let v = slice._column[i] else { return nil }
        return v as Any
    }
    mutating func setValue(_ v: Any?, atBase i: Int) {
        slice._column[i] = _tdCast(v, T.self, slice.name)
    }
    func isNil(atBase i: Int) -> Bool { slice._column.isNil(at: i) }
    func subslice(_ r: [Range<Int>]) -> AnyColumnSlice {
        AnyColumnSlice(_slice: DiscontiguousColumnSlice(column: slice._column, ranges: r))
    }
    func distinctSlice() -> AnyColumnSlice {
        var seen = Set<AnyHashable?>()
        var keep: [Int] = []
        for r in slice._ranges {
            for i in r where seen.insert(_tdHashableOpt(value(atBase: i))).inserted { keep.append(i) }
        }
        return subslice(_tdRanges(fromSorted: keep))
    }
    func categorical() -> AnyCategoricalSummary {
        var vals: [AnyHashable?] = []
        vals.reserveCapacity(count)
        for r in slice._ranges {
            for i in r { vals.append(_tdHashableOpt(value(atBase: i))) }
        }
        let s: CategoricalSummary<AnyHashable> = _tdCategoricalSummary(vals)
        return AnyCategoricalSummary(someCount: s.someCount, noneCount: s.noneCount, uniqueCount: s.uniqueCount,
                                     mode: s.mode.map { $0.base }, modeType: T.self)
    }
    func toColumn() -> AnyColumn {
        AnyColumn(_column: Column<T>(name: slice.name, contents: slice._values))
    }
}

// MARK: - AnyColumn

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct AnyColumn: AnyColumnProtocol, Hashable {
    internal var _box: any _TDAnyColumnBox

    internal init<T>(_column: Column<T>) {
        _box = _TDColumnBox(column: _column)
    }

    public var name: String {
        get { _box.name }
        set { _box.name = newValue }
    }

    public var wrappedElementType: any Any.Type { _box.wrappedType }

    public var prototype: any AnyColumnPrototype { _box.prototype }

    public var count: Int { _box.count }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public var missingCount: Int { _box.missingCount }

    /// a coluna tipada; outro tipo é erro de programação
    public func assumingType<T>(_ type: T.Type) -> Column<T> {
        guard let b = _box as? _TDColumnBox<T> else {
            preconditionFailure("TabularData: a coluna '\(name)' é de \(wrappedElementType), não de \(T.self)")
        }
        return b.column
    }

    public func isNil(at index: Int) -> Bool { _box.isNil(at: index) }

    public mutating func append(_ element: Any?) { _box.append(element) }

    public mutating func append(contentsOf other: AnyColumn) { _box.appendContents(of: other) }

    public mutating func append(contentsOf other: AnyColumnSlice) { _box.appendContents(of: other) }

    public mutating func remove(at index: Int) { _box.remove(at: index) }

    public static func == (lhs: AnyColumn, rhs: AnyColumn) -> Bool {
        lhs._box.isEqual(to: rhs)
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(count)
        for i in 0..<count { hasher.combine(_tdHashableOpt(_box.value(at: i))) }
    }
}

@available(*, unavailable)
extension AnyColumn: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumn: RandomAccessCollection, MutableCollection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { count }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }

    public subscript(position: Int) -> Any? {
        get {
            precondition(position >= 0 && position < count, "AnyColumn: posição fora da coluna")
            return _box.value(at: position)
        }
        set {
            precondition(position >= 0 && position < count, "AnyColumn: posição fora da coluna")
            _box.setValue(newValue, at: position)
        }
    }

    public subscript(range: Range<Int>) -> AnyColumnSlice {
        get {
            precondition(range.lowerBound >= 0 && range.upperBound <= count, "AnyColumn: faixa fora da coluna")
            return _box.slice([range]).withOrigin(range.lowerBound)
        }
        set {
            precondition(range.count == newValue.count, "AnyColumn: a fatia nova tem outro tamanho")
            var k = newValue.startIndex
            for i in range {
                _box.setValue(newValue[k], at: i)
                k += 1
            }
        }
    }

    public subscript<C>(mask: C) -> AnyColumnSlice where C: Collection, C.Element == Bool {
        var keep: [Int] = []
        var i = 0
        for m in mask {
            if i >= count { break }
            if m { keep.append(i) }
            i += 1
        }
        return _box.slice(_tdRanges(fromSorted: keep))
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Element = Any?
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Index = Int
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = Range<Int>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<AnyColumn>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = AnyColumnSlice
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumn {
    public func distinct() -> AnyColumnSlice {
        self[0..<count].distinct()
    }
}

// MARK: - AnyColumnSlice

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct AnyColumnSlice: AnyColumnProtocol, Hashable {
    internal var _box: any _TDAnySliceBox
    /// a posição do primeiro elemento (o primeiro índice da base)
    internal var _origin: Int

    internal init<T>(_slice: DiscontiguousColumnSlice<T>) {
        _box = _TDSliceBox(slice: _slice)
        _origin = _tdStart(_slice._ranges)
    }

    internal init(_box: any _TDAnySliceBox, origin: Int) {
        self._box = _box
        self._origin = origin
    }

    public var name: String {
        get { _box.name }
        set { _box.name = newValue }
    }

    public var wrappedElementType: any Any.Type { _box.wrappedType }

    public var count: Int { _box.count }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public var missingCount: Int { _box.missingCount }

    /// a fatia tipada; outro tipo é erro de programação
    public func assumingType<T>(_ type: T.Type) -> DiscontiguousColumnSlice<T> {
        guard let b = _box as? _TDSliceBox<T> else {
            preconditionFailure("TabularData: a fatia '\(name)' é de \(wrappedElementType), não de \(T.self)")
        }
        return b.slice
    }

    internal func _base(_ position: Int) -> Int {
        precondition(position >= _origin && position < _origin + count, "AnyColumnSlice: posição fora da fatia")
        return _tdBaseIndex(_box.ranges, offset: position - _origin)
    }

    public func isNil(at index: Int) -> Bool {
        _box.isNil(atBase: _base(index))
    }

    public static func == (lhs: AnyColumnSlice, rhs: AnyColumnSlice) -> Bool {
        guard lhs.name == rhs.name, lhs.wrappedElementType == rhs.wrappedElementType, lhs.count == rhs.count else {
            return false
        }
        for k in 0..<lhs.count where !_tdEqual(lhs[lhs._origin + k], rhs[rhs._origin + k]) { return false }
        return true
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(count)
        for k in 0..<count { hasher.combine(_tdHashableOpt(self[_origin + k])) }
    }
}

@available(*, unavailable)
extension AnyColumnSlice: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumnSlice: RandomAccessCollection, MutableCollection {
    public var startIndex: Int { _origin }
    public var endIndex: Int { _origin + count }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }

    public subscript(position: Int) -> Any? {
        get { _box.value(atBase: _base(position)) }
        set { _box.setValue(newValue, atBase: _base(position)) }
    }

    public subscript(range: Range<Int>) -> AnyColumnSlice {
        get {
            precondition(range.lowerBound >= startIndex && range.upperBound <= endIndex, "AnyColumnSlice: faixa fora da fatia")
            if range.isEmpty { return AnyColumnSlice(_box: _box.subslice([])._box, origin: range.lowerBound) }
            let first = _tdBaseIndex(_box.ranges, offset: range.lowerBound - _origin)
            let last = _tdBaseIndex(_box.ranges, offset: range.upperBound - 1 - _origin)
            let sub = _box.subslice(_tdClamp(_box.ranges, to: first..<(last + 1)))
            return AnyColumnSlice(_box: sub._box, origin: range.lowerBound)
        }
        set {
            precondition(range.count == newValue.count, "AnyColumnSlice: a fatia nova tem outro tamanho")
            var k = newValue.startIndex
            for p in range {
                self[p] = newValue[k]
                k += 1
            }
        }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Element = Any?
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Index = Int
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = Range<Int>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<AnyColumnSlice>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = AnyColumnSlice
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumnSlice {
    internal func withOrigin(_ o: Int) -> AnyColumnSlice {
        AnyColumnSlice(_box: _box, origin: o)
    }

    public func distinct() -> AnyColumnSlice {
        _box.distinctSlice()
    }

    public func summary() -> AnyCategoricalSummary {
        _box.categorical()
    }
}
