// mOS — overlay Swift do TabularData: o DataFrame, o DataFrame.Slice, o Row e o Rows. O DataFrame guarda as
// colunas apagadas de tipo (AnyColumn) e um mapa de apelidos; o Slice guarda um DataFrame-base (já com as colunas
// escolhidas) e as faixas de linhas, com os índices da base; Rows e Row também apontam para a base.
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation
import Combine

// MARK: - DataFrame

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
@dynamicMemberLookup public struct DataFrame: DataFrameProtocol {
    internal var _columns: [AnyColumn]
    internal var _aliases: [String: [String]]

    public var columns: [AnyColumn] { _columns }

    internal var _rowCount: Int { _columns.first?.count ?? 0 }

    public var rows: DataFrame.Rows {
        get { Rows(_base: self, _ranges: _rowCount > 0 ? [0..<_rowCount] : []) }
        set {
            let n = newValue._base._rowCount
            if newValue._ranges == (n > 0 ? [0..<n] : []) {
                self = newValue._base
            } else {
                let a = _aliases
                self = newValue._base._gather(_tdIndices(newValue._ranges))
                _aliases = a
            }
        }
    }

    public var shape: (rows: Int, columns: Int) { (_rowCount, _columns.count) }

    public init() {
        _columns = []
        _aliases = [:]
    }

    public init<S>(columns: S) where S: Sequence, S.Element == AnyColumn {
        self.init()
        for c in columns { append(column: c) }
    }

    public init(_ other: DataFrame.Slice) {
        self = other._base._gather(_tdIndices(other._ranges))
    }

    internal init(_columns: [AnyColumn]) {
        self._columns = _columns
        self._aliases = [:]
    }

    /// as linhas da base nos índices dados (-1 = linha toda nil), sem os apelidos
    internal func _gather(_ indices: [Int]) -> DataFrame {
        DataFrame(_columns: _columns.map { $0._box.gather(indices) })
    }

    public func indexOfColumn(_ columnName: String) -> Int? {
        if let i = _columns.firstIndex(where: { $0.name == columnName }) { return i }
        if let names = _aliases[columnName] {
            for n in names {
                if let i = _columns.firstIndex(where: { $0.name == n }) { return i }
            }
        }
        return nil
    }

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    @inlinable public func containsColumn<T>(_ id: ColumnID<T>) -> Bool {
        guard let index = indexOfColumn(id.name) else {
            return false
        }
        return columns[index].wrappedElementType == T.self
    }

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    @inlinable public func containsColumn<T>(_ name: String, _ type: T.Type) -> Bool {
        guard let index = indexOfColumn(name) else {
            return false
        }
        return columns[index].wrappedElementType == T.self
    }

    @available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
    @inlinable public func containsColumn(_ name: String) -> Bool {
        indexOfColumn(name) != nil
    }

    public func columnNames(forAlias alias: String) -> [String] {
        _aliases[alias] ?? []
    }

    public mutating func addAlias(_ alias: String, forColumn columnName: String) {
        precondition(_columns.contains(where: { $0.name == columnName }), "DataFrame: não há coluna '\(columnName)'")
        var list = _aliases[alias] ?? []
        if !list.contains(columnName) { list.append(columnName) }
        _aliases[alias] = list
    }

    public mutating func removeAlias(_ alias: String) {
        _aliases[alias] = nil
    }

    internal func _index(_ name: String) -> Int {
        guard let i = indexOfColumn(name) else {
            preconditionFailure("There is no column named '\(name)' in the DataFrame.")
        }
        return i
    }

    public mutating func append<T>(column: Column<T>) {
        append(column: column.eraseToAnyColumn())
    }

    public mutating func append(column: AnyColumn) {
        insert(column: column, at: _columns.count)
    }

    public mutating func insert<T>(column: Column<T>, at index: Int) {
        insert(column: column.eraseToAnyColumn(), at: index)
    }

    public mutating func insert(column: AnyColumn, at index: Int) {
        precondition(!_columns.contains(where: { $0.name == column.name }),
                     "DataFrame: já existe uma coluna '\(column.name)'")
        precondition(_columns.isEmpty || column.count == _rowCount,
                     "DataFrame: a coluna '\(column.name)' tem \(column.count) linhas; o DataFrame tem \(_rowCount)")
        _columns.insert(column, at: index)
    }

    @discardableResult
    public mutating func removeColumn<T>(_ id: ColumnID<T>) -> Column<T> {
        removeColumn(id.name).assumingType(T.self)
    }

    @discardableResult
    public mutating func removeColumn(_ name: String) -> AnyColumn {
        let i = _index(name)
        let c = _columns.remove(at: i)
        for (k, v) in _aliases {
            let rest = v.filter { $0 != c.name }
            _aliases[k] = rest.isEmpty ? nil : rest
        }
        return c
    }

    public mutating func transformColumn<From, To>(_ id: ColumnID<From>, _ transform: (From?) throws -> To?) rethrows {
        try transformColumn(id.name, transform)
    }

    public mutating func transformColumn<From, To>(_ id: ColumnID<From>, _ transform: (From) throws -> To?) rethrows {
        try transformColumn(id.name, transform)
    }

    public mutating func transformColumn<From, To>(_ name: String, _ transform: (From?) throws -> To?) rethrows {
        let i = _index(name)
        let c = _columns[i].assumingType(From.self)
        _columns[i] = try c.map(transform).eraseToAnyColumn()
    }

    public mutating func transformColumn<From, To>(_ name: String, _ transform: (From) throws -> To?) rethrows {
        let i = _index(name)
        let c = _columns[i].assumingType(From.self)
        _columns[i] = try c.mapNonNil(transform).eraseToAnyColumn()
    }

    internal mutating func _setRow(_ row: DataFrame.Row, at index: Int) {
        precondition(row.count == _columns.count, "DataFrame: a linha tem \(row.count) valores; o DataFrame tem \(_columns.count) colunas")
        for i in 0..<_columns.count { _columns[i]._box.setValue(row[i], at: index) }
    }

    public mutating func append(row: DataFrame.Row) {
        precondition(row.count == _columns.count, "DataFrame: a linha tem \(row.count) valores; o DataFrame tem \(_columns.count) colunas")
        for i in 0..<_columns.count { _columns[i].append(row[i]) }
    }

    public mutating func append(row: Any?...) {
        precondition(row.count == _columns.count, "DataFrame: a linha tem \(row.count) valores; o DataFrame tem \(_columns.count) colunas")
        for i in 0..<_columns.count { _columns[i].append(row[i]) }
    }

    public mutating func append(valuesByColumn dictionary: [String: Any?]) {
        for k in dictionary.keys {
            precondition(indexOfColumn(k) != nil, "There is no column named '\(k)' in the DataFrame.")
        }
        for i in 0..<_columns.count {
            if let v = dictionary[_columns[i].name] { _columns[i].append(v) } else { _columns[i].append(nil) }
        }
    }

    public mutating func appendEmptyRow() {
        for i in 0..<_columns.count { _columns[i].append(nil) }
    }

    public mutating func insert(row: DataFrame.Row, at index: Int) {
        precondition(row.count == _columns.count, "DataFrame: a linha tem \(row.count) valores; o DataFrame tem \(_columns.count) colunas")
        for i in 0..<_columns.count { _columns[i]._box.insert(row[i], at: index) }
    }

    public mutating func removeRow(at index: Int) {
        precondition(index >= 0 && index < _rowCount, "DataFrame: linha \(index) fora do DataFrame")
        for i in 0..<_columns.count { _columns[i].remove(at: index) }
    }

    public func prefix(_ maxLength: Int) -> DataFrame.Slice {
        precondition(maxLength >= 0, "DataFrame: tamanho negativo")
        return DataFrame.Slice(_base: self, _ranges: [0..<Swift.min(maxLength, _rowCount)])
    }

    public func suffix(_ maxLength: Int) -> DataFrame.Slice {
        precondition(maxLength >= 0, "DataFrame: tamanho negativo")
        return DataFrame.Slice(_base: self, _ranges: [Swift.max(0, _rowCount - maxLength)..<_rowCount])
    }

    public mutating func append(rowsOf other: DataFrame) {
        if _columns.isEmpty {
            let a = _aliases
            self = other
            _aliases = a
            return
        }
        precondition(other._columns.count == _columns.count, "DataFrame: os DataFrames têm colunas diferentes")
        for i in 0..<_columns.count {
            guard let j = other._columns.firstIndex(where: { $0.name == _columns[i].name }) else {
                preconditionFailure("DataFrame: o outro DataFrame não tem a coluna '\(_columns[i].name)'")
            }
            _columns[i].append(contentsOf: other._columns[j])
        }
    }

    public mutating func append(_ other: DataFrame) {
        append(rowsOf: other)
    }

    public mutating func append(_ other: DataFrame.Slice) {
        if _columns.isEmpty {
            let a = _aliases
            self = DataFrame(other)
            _aliases = a
            return
        }
        precondition(other._base._columns.count == _columns.count, "DataFrame: os DataFrames têm colunas diferentes")
        for i in 0..<_columns.count {
            guard let j = other._base._columns.firstIndex(where: { $0.name == _columns[i].name }) else {
                preconditionFailure("DataFrame: a fatia não tem a coluna '\(_columns[i].name)'")
            }
            _columns[i].append(contentsOf: other._base._columns[j]._box.slice(other._ranges))
        }
    }

    public func filter<T>(on columnName: String, _ type: T.Type, _ isIncluded: (T?) throws -> Bool) rethrows -> DataFrame.Slice {
        let c = _columns[_index(columnName)].assumingType(T.self)
        var keep: [Int] = []
        for i in 0..<c.count {
            if try isIncluded(c[i]) { keep.append(i) }
        }
        return DataFrame.Slice(_base: self, _ranges: _tdRanges(fromSorted: keep))
    }

    public func filter<T>(on columnID: ColumnID<T>, _ isIncluded: (T?) throws -> Bool) rethrows -> DataFrame.Slice {
        try filter(on: columnID.name, T.self, isIncluded)
    }

    public func filter(_ isIncluded: (DataFrame.Row) throws -> Bool) rethrows -> DataFrame.Slice {
        var keep: [Int] = []
        for i in 0..<_rowCount {
            if try isIncluded(Row(_base: self, index: i)) { keep.append(i) }
        }
        return DataFrame.Slice(_base: self, _ranges: _tdRanges(fromSorted: keep))
    }

    public func selecting<S>(columnNames: S) -> DataFrame where S: Sequence, S.Element == String {
        var out = DataFrame()
        for n in columnNames { out.append(column: _columns[_index(n)]) }
        return out
    }

    public func selecting(columnNames: String...) -> DataFrame {
        selecting(columnNames: columnNames)
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias ColumnType = AnyColumn
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public var base: DataFrame { self }
}

extension DataFrame {
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public mutating func renameColumn(_ name: String, to newName: String) {
        let i = _index(name)
        precondition(name == newName || indexOfColumn(newName) == nil, "DataFrame: já existe uma coluna '\(newName)'")
        let old = _columns[i].name
        _columns[i].name = newName
        for (k, v) in _aliases { _aliases[k] = v.map { $0 == old ? newName : $0 } }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public mutating func replaceColumn(_ name: String, with newColumn: AnyColumn) {
        let i = _index(name)
        precondition(newColumn.count == _rowCount || _columns.count == 1,
                     "DataFrame: a coluna nova tem \(newColumn.count) linhas; o DataFrame tem \(_rowCount)")
        _columns[i] = newColumn
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public mutating func replaceColumn<T>(_ id: ColumnID<T>, with newColumn: AnyColumn) {
        replaceColumn(id.name, with: newColumn)
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public mutating func replaceColumn<T>(_ name: String, with newColumn: Column<T>) {
        replaceColumn(name, with: newColumn.eraseToAnyColumn())
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public mutating func replaceColumn<T, U>(_ id: ColumnID<T>, with newColumn: Column<U>) {
        replaceColumn(id.name, with: newColumn.eraseToAnyColumn())
    }
}

// MARK: - subscripts

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public subscript(dynamicMember columnName: String) -> AnyColumn {
        get { self[columnName] }
        set { self[columnName] = newValue }
    }

    public subscript(columnName: String) -> AnyColumn {
        get {
            guard let columnIndex = indexOfColumn(columnName) else {
                fatalError("There is no column named '\(columnName)' in the DataFrame.")
            }
            return columns[columnIndex]
        }
        set {
            if indexOfColumn(columnName) != nil {
                replaceColumn(columnName, with: newValue)
            } else {
                var newColumn = newValue
                newColumn.name = columnName
                append(column: newColumn)
            }
        }
    }

    @_disfavoredOverload public subscript<T>(columnName: String, type: T.Type = T.self) -> [T?] {
        get {
            guard let columnIndex = indexOfColumn(columnName) else {
                fatalError("There is no column named '\(columnName)' in the DataFrame.")
            }
            return Array(self[column: columnIndex, T.self])
        }
        set {
            if indexOfColumn(columnName) != nil {
                replaceColumn(columnName, with: Column(name: columnName, contents: newValue).eraseToAnyColumn())
            } else {
                append(column: Column(name: columnName, contents: newValue))
            }
        }
    }

    public subscript<T>(columnName: String, type: T.Type) -> Column<T> {
        get { _columns[_index(columnName)].assumingType(T.self) }
        set {
            if indexOfColumn(columnName) != nil {
                replaceColumn(columnName, with: newValue.eraseToAnyColumn())
            } else {
                var newColumn = newValue
                newColumn.name = columnName
                append(column: newColumn)
            }
        }
    }

    public subscript<T>(id: ColumnID<T>) -> Column<T> {
        get { _columns[_index(id.name)].assumingType(T.self) }
        set {
            if indexOfColumn(id.name) != nil {
                replaceColumn(id.name, with: newValue.eraseToAnyColumn())
            } else {
                var newColumn = newValue
                newColumn.name = id.name
                append(column: newColumn)
            }
        }
    }

    public subscript<S>(columnNames: S) -> DataFrame where S: Sequence, S.Element == String {
        selecting(columnNames: columnNames)
    }

    public subscript(column index: Int) -> AnyColumn {
        get { _columns[index] }
        set {
            precondition(newValue.count == _rowCount || _columns.count == 1, "DataFrame: a coluna nova tem outro número de linhas")
            _columns[index] = newValue
        }
    }

    public subscript<T>(column index: Int, type: T.Type) -> Column<T> {
        get { _columns[index].assumingType(T.self) }
        set {
            precondition(newValue.count == _rowCount || _columns.count == 1, "DataFrame: a coluna nova tem outro número de linhas")
            _columns[index] = newValue.eraseToAnyColumn()
        }
    }

    public subscript(row index: Int) -> DataFrame.Row {
        get {
            precondition(index >= 0 && index < _rowCount, "DataFrame: linha \(index) fora do DataFrame")
            return Row(_base: self, index: index)
        }
        set { _setRow(newValue, at: index) }
    }

    public subscript<C>(mask: C) -> DataFrame.Slice where C: Collection, C.Element == Bool {
        var keep: [Int] = []
        var i = 0
        for m in mask {
            if i >= _rowCount { break }
            if m { keep.append(i) }
            i += 1
        }
        return DataFrame.Slice(_base: self, _ranges: _tdRanges(fromSorted: keep))
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame: Hashable {
    public static func == (lhs: DataFrame, rhs: DataFrame) -> Bool {
        lhs._columns == rhs._columns
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_columns)
    }
}

/// coluna com o tipo dinâmico do primeiro valor presente (sem valor: Column<Any>)
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdColumnOfType<T>(_ type: T.Type, _ name: String, _ values: [Any?]) -> AnyColumn {
    var c = Column<T>(name: name, capacity: values.count)
    for v in values { c._appendOptional(_tdCast(v, T.self, name)) }
    return c.eraseToAnyColumn()
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdInferColumn(_ name: String, _ values: [Any?]) -> AnyColumn {
    for v in values {
        if let v = v {
            func make<V>(_ x: V) -> AnyColumn { _tdColumnOfType(V.self, name, values) }
            return _openExistential(v, do: make)
        }
    }
    return _tdColumnOfType(Any.self, name, values)
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame: ExpressibleByDictionaryLiteral {
    public init(dictionaryLiteral elements: (String, [Any?])...) {
        self.init()
        for (name, values) in elements { append(column: _tdInferColumn(name, values)) }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Key = String
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Value = [Any?]
}

// MARK: - DataFrame.Slice

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    @dynamicMemberLookup public struct Slice: DataFrameProtocol {
        internal var _base: DataFrame
        internal var _ranges: [Range<Int>]

        internal init(_base: DataFrame, _ranges: [Range<Int>]) {
            self._base = _base
            self._ranges = _tdClamp(_tdNormalize(_ranges), to: 0..<_base._rowCount)
        }

        public var base: DataFrame { _base }

        public var rows: DataFrame.Rows {
            get { Rows(_base: _base, _ranges: _ranges) }
            set {
                _base = newValue._base
                _ranges = newValue._ranges
            }
        }

        public var columns: [AnyColumnSlice] {
            _base._columns.map { $0._box.slice(_ranges) }
        }

        public var shape: (rows: Int, columns: Int) { (_tdCount(_ranges), _base._columns.count) }

        @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
        public typealias ColumnType = AnyColumnSlice
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Slice {
    public subscript(dynamicMember columnName: String) -> AnyColumnSlice {
        self[columnName]
    }

    public subscript(columnName: String) -> AnyColumnSlice {
        _base._columns[_base._index(columnName)]._box.slice(_ranges)
    }

    public subscript<T>(columnName: String, type: T.Type) -> DiscontiguousColumnSlice<T> {
        DiscontiguousColumnSlice(column: _base._columns[_base._index(columnName)].assumingType(T.self), ranges: _ranges)
    }

    public subscript<T>(columnID: ColumnID<T>) -> DiscontiguousColumnSlice<T> {
        self[columnID.name, T.self]
    }

    public subscript<T>(column index: Int, type: T.Type) -> DiscontiguousColumnSlice<T> {
        DiscontiguousColumnSlice(column: _base._columns[index].assumingType(T.self), ranges: _ranges)
    }

    public subscript<S>(columnNames: S) -> DataFrame.Slice where S: Sequence, S.Element == String {
        selecting(columnNames: columnNames)
    }

    public func filter<T>(on columnName: String, _ type: T.Type, _ isIncluded: (T?) throws -> Bool) rethrows -> DataFrame.Slice {
        let c = _base._columns[_base._index(columnName)].assumingType(T.self)
        var keep: [Int] = []
        for r in _ranges {
            for i in r {
                if try isIncluded(c[i]) { keep.append(i) }
            }
        }
        return DataFrame.Slice(_base: _base, _ranges: _tdRanges(fromSorted: keep))
    }

    public func filter<T>(on columnID: ColumnID<T>, _ isIncluded: (T?) throws -> Bool) rethrows -> DataFrame.Slice {
        try filter(on: columnID.name, T.self, isIncluded)
    }

    public func prefix(_ length: Int) -> DataFrame.Slice {
        precondition(length >= 0, "DataFrame.Slice: tamanho negativo")
        let idx = _tdIndices(_ranges)
        return DataFrame.Slice(_base: _base, _ranges: _tdRanges(fromSorted: Array(idx.prefix(length))))
    }

    public func prefix(through position: Int) -> DataFrame.Slice {
        DataFrame.Slice(_base: _base, _ranges: _tdClamp(_ranges, to: Int.min..<(position + 1)))
    }

    public func prefix(upTo position: Int) -> DataFrame.Slice {
        DataFrame.Slice(_base: _base, _ranges: _tdClamp(_ranges, to: Int.min..<position))
    }

    public func suffix(_ length: Int) -> DataFrame.Slice {
        precondition(length >= 0, "DataFrame.Slice: tamanho negativo")
        let idx = _tdIndices(_ranges)
        return DataFrame.Slice(_base: _base, _ranges: _tdRanges(fromSorted: Array(idx.suffix(length))))
    }

    public func suffix(from position: Int) -> DataFrame.Slice {
        DataFrame.Slice(_base: _base, _ranges: _tdClamp(_ranges, to: position..<Int.max))
    }

    public func selecting<S>(columnNames: S) -> DataFrame.Slice where S: Sequence, S.Element == String {
        DataFrame.Slice(_base: _base.selecting(columnNames: columnNames), _ranges: _ranges)
    }

    public func selecting(columnNames: String...) -> DataFrame.Slice {
        selecting(columnNames: columnNames)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Slice: Hashable {
    public static func == (lhs: DataFrame.Slice, rhs: DataFrame.Slice) -> Bool {
        DataFrame(lhs) == DataFrame(rhs)
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(DataFrame(self))
    }
}

// MARK: - Row

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public struct Row {
        internal var _base: DataFrame

        public var base: DataFrame { _base }

        public let index: Int

        internal init(_base: DataFrame, index: Int) {
            self._base = _base
            self.index = index
        }

        public subscript<T>(position: Int, type: T.Type) -> T? {
            get { _base._columns[position].assumingType(T.self)[index] }
            set { _base._columns[position]._box.setValue(newValue, at: index) }
        }

        public subscript<T>(columnName: String, type: T.Type) -> T? {
            get { self[_base._index(columnName), T.self] }
            set { self[_base._index(columnName), T.self] = newValue }
        }

        public subscript(columnName: String) -> Any? {
            get { _base._columns[_base._index(columnName)][index] }
            set { _base._columns[_base._index(columnName)][index] = newValue }
        }

        public subscript<T>(columnID: ColumnID<T>) -> T? {
            get { self[columnID.name, T.self] }
            set { self[columnID.name, T.self] = newValue }
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Row: RandomAccessCollection, MutableCollection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { _base._columns.count }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }
    public var count: Int { _base._columns.count }

    public subscript(position: Int) -> Any? {
        get { _base._columns[position][index] }
        set { _base._columns[position][index] = newValue }
    }

    public subscript(bounds: Range<Int>) -> Swift.Slice<DataFrame.Row> {
        get { Swift.Slice(base: self, bounds: bounds) }
        set {
            precondition(bounds.count == newValue.count, "DataFrame.Row: a fatia nova tem outro tamanho")
            var k = newValue.startIndex
            for p in bounds {
                self[p] = newValue[k]
                k = newValue.index(after: k)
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
    public typealias Iterator = IndexingIterator<DataFrame.Row>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = Swift.Slice<DataFrame.Row>
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Row: Hashable {
    public static func == (lhs: DataFrame.Row, rhs: DataFrame.Row) -> Bool {
        guard lhs.count == rhs.count else { return false }
        for i in 0..<lhs.count where !_tdEqual(lhs[i], rhs[i]) { return false }
        return true
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(count)
        for i in 0..<count { hasher.combine(_tdHashableOpt(self[i])) }
    }
}

// MARK: - Rows

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public struct Rows: BidirectionalCollection, MutableCollection {
        internal var _base: DataFrame
        internal var _ranges: [Range<Int>]

        internal init(_base: DataFrame, _ranges: [Range<Int>]) {
            self._base = _base
            self._ranges = _ranges
        }

        public var startIndex: Int { _tdStart(_ranges) }
        public var endIndex: Int { _tdEnd(_ranges) }
        public var count: Int { _tdCount(_ranges) }
        public func index(after i: Int) -> Int { _tdIndex(after: i, in: _ranges) }
        public func index(before i: Int) -> Int { _tdIndex(before: i, in: _ranges) }

        public subscript(position: Int) -> DataFrame.Row {
            get {
                precondition(_tdRangeIndex(_ranges, containing: position) != nil, "DataFrame.Rows: linha \(position) fora das linhas")
                return Row(_base: _base, index: position)
            }
            set {
                precondition(_tdRangeIndex(_ranges, containing: position) != nil, "DataFrame.Rows: linha \(position) fora das linhas")
                _base._setRow(newValue, at: position)
            }
        }

        public subscript(bounds: Range<Int>) -> DataFrame.Rows {
            get { Rows(_base: _base, _ranges: _tdClamp(_ranges, to: bounds)) }
            set {
                let dst = _tdIndices(_tdClamp(_ranges, to: bounds))
                precondition(dst.count == newValue.count, "DataFrame.Rows: as linhas novas têm outro tamanho")
                var k = newValue.startIndex
                for i in dst {
                    _base._setRow(newValue[k], at: i)
                    k = newValue.index(after: k)
                }
            }
        }

        @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
        public typealias Element = DataFrame.Row
        @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
        public typealias Index = Int
        @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
        public typealias Indices = DefaultIndices<DataFrame.Rows>
        @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
        public typealias Iterator = IndexingIterator<DataFrame.Rows>
        @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
        public typealias SubSequence = DataFrame.Rows
    }
}

// MARK: - DataFrameProtocol: o básico

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    public var isEmpty: Bool { rows.isEmpty }

    public subscript(range: Range<Int>) -> DataFrame.Slice {
        get {
            let r = rows
            return DataFrame.Slice(_base: r._base, _ranges: _tdClamp(r._ranges, to: range))
        }
        set {
            var r = rows
            let dst = _tdIndices(_tdClamp(r._ranges, to: range))
            let src = newValue.rows
            precondition(dst.count == src.count, "DataFrame: a fatia nova tem outro número de linhas")
            var k = src.startIndex
            for i in dst {
                r[i] = src[k]
                k = src.index(after: k)
            }
            rows = r
        }
    }

    @inlinable public subscript<R>(r: R) -> DataFrame.Slice where R: RangeExpression, R.Bound == Int {
        get {
            self[r.relative(to: rows.indices)]
        }
        set {
            self[r.relative(to: rows.indices)] = newValue
        }
    }

    /// os índices (da base) das linhas, em ordem
    internal var _tdRowIndices: [Int] { _tdIndices(rows._ranges) }

    /// as linhas num DataFrame novo
    internal func _tdMaterialize() -> DataFrame {
        let r = rows
        let n = r._base._rowCount
        if r._ranges == (n > 0 ? [0..<n] : []) { return r._base }
        return r._base._gather(_tdIndices(r._ranges))
    }
}

// MARK: - divisões aleatórias

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    public func randomSplit(by proportion: Double, seed: Int? = nil) -> (DataFrame.Slice, DataFrame.Slice) {
        if let s = seed {
            var g = _TDSeededGenerator(seed: s)
            return randomSplit(by: proportion, using: &g)
        }
        var g = SystemRandomNumberGenerator()
        return randomSplit(by: proportion, using: &g)
    }

    public func randomSplit<G>(by proportion: Double, using generator: inout G) -> (DataFrame.Slice, DataFrame.Slice)
        where G: RandomNumberGenerator {
        precondition(proportion >= 0 && proportion <= 1, "DataFrame: a proporção tem de estar entre 0 e 1")
        let b = base
        var idx = _tdRowIndices
        idx.shuffle(using: &generator)
        let n = Int((proportion * Double(idx.count)).rounded())
        let first = Array(idx.prefix(n)).sorted()
        let second = Array(idx.dropFirst(n)).sorted()
        return (DataFrame.Slice(_base: b, _ranges: _tdRanges(fromSorted: first)),
                DataFrame.Slice(_base: b, _ranges: _tdRanges(fromSorted: second)))
    }

    /// divide cada estrato (linhas com a mesma chave) na proporção pedida
    internal func _tdStratified(_ key: (Int) -> AnyHashable?, _ proportion: Double, _ seed: Int?) -> (DataFrame, DataFrame) {
        precondition(proportion >= 0 && proportion <= 1, "DataFrame: a proporção tem de estar entre 0 e 1")
        let b = base
        var groups: [AnyHashable?: [Int]] = [:]
        var order: [AnyHashable?] = []
        for i in _tdRowIndices {
            let k = key(i)
            if groups[k] == nil { order.append(k) }
            groups[k, default: []].append(i)
        }
        var sys = SystemRandomNumberGenerator()
        var seeded = _TDSeededGenerator(seed: seed ?? 0)
        var first: [Int] = []
        var second: [Int] = []
        for k in order {
            var g = groups[k] ?? []
            if seed != nil { g.shuffle(using: &seeded) } else { g.shuffle(using: &sys) }
            let n = Int((proportion * Double(g.count)).rounded())
            first.append(contentsOf: g.prefix(n))
            second.append(contentsOf: g.dropFirst(n))
        }
        return (b._gather(first.sorted()), b._gather(second.sorted()))
    }

    public func stratifiedSplit(on columnName: String, by proportion: Double, randomSeed: Int? = nil) -> (DataFrame, DataFrame) {
        let c = base[columnName]
        return _tdStratified({ _tdHashableOpt(c[$0]) }, proportion, randomSeed)
    }

    public func stratifiedSplit(on columnNames: String..., by proportion: Double, randomSeed: Int? = nil) -> (DataFrame, DataFrame) {
        let cs = columnNames.map { base[$0] }
        return _tdStratified({ i in AnyHashable(cs.map { _tdHashableOpt($0[i]) }) }, proportion, randomSeed)
    }

    public func stratifiedSplit<T>(on columnID: ColumnID<T>, by proportion: Double, randomSeed: Int? = nil) -> (DataFrame, DataFrame)
        where T: Hashable {
        let c = base[columnID]
        return _tdStratified({ c[$0].map { AnyHashable($0) } }, proportion, randomSeed)
    }

    public func stratifiedSplit<T0, T1>(on columnID0: ColumnID<T0>, _ columnID1: ColumnID<T1>, by proportion: Double,
                                        randomSeed: Int? = nil) -> (DataFrame, DataFrame) where T0: Hashable, T1: Hashable {
        let c0 = base[columnID0]
        let c1 = base[columnID1]
        return _tdStratified({ i in AnyHashable([c0[i].map { AnyHashable($0) }, c1[i].map { AnyHashable($0) }]) },
                             proportion, randomSeed)
    }

    public func stratifiedSplit<T0, T1, T2>(on columnID0: ColumnID<T0>, _ columnID1: ColumnID<T1>, _ columnID2: ColumnID<T2>,
                                            by proportion: Double, randomSeed: Int? = nil) -> (DataFrame, DataFrame)
        where T0: Hashable, T1: Hashable, T2: Hashable {
        let c0 = base[columnID0]
        let c1 = base[columnID1]
        let c2 = base[columnID2]
        return _tdStratified({ i in
            AnyHashable([c0[i].map { AnyHashable($0) }, c1[i].map { AnyHashable($0) }, c2[i].map { AnyHashable($0) }])
        }, proportion, randomSeed)
    }
}

// MARK: - ordenação

/// ordenação estável dos índices (empate: a ordem original)
internal func _tdStableSorted(_ idx: [Int], _ less: (Int, Int) throws -> Bool) rethrows -> [Int] {
    var e = Array(idx.enumerated())
    try e.sort { a, b in
        if try less(a.element, b.element) { return true }
        if try less(b.element, a.element) { return false }
        return a.offset < b.offset
    }
    return e.map { $0.element }
}

/// a < b na ordem pedida, com nil antes de qualquer valor na ordem crescente
internal func _tdOptOrdered<T: Comparable>(_ a: T?, _ b: T?, _ order: Order) -> Bool {
    switch (a, b) {
    case (nil, nil): return false
    case (nil, _): return order == .ascending
    case (_, nil): return order == .descending
    case let (x?, y?): return order == .ascending ? x < y : x > y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    public func sorted(on columnName: String, order: Order = .ascending) -> DataFrame {
        let b = base
        let c = b[columnName]
        return b._gather(_tdStableSorted(_tdRowIndices) { _tdOrdered(c[$0], c[$1], order) })
    }

    public func sorted<T>(on columnName: String, _ type: T.Type, order: Order = .ascending) -> DataFrame where T: Comparable {
        let b = base
        let c = b[columnName, T.self]
        return b._gather(_tdStableSorted(_tdRowIndices) { _tdOptOrdered(c[$0], c[$1], order) })
    }

    public func sorted<T>(on columnID: ColumnID<T>, order: Order = .ascending) -> DataFrame where T: Comparable {
        sorted(on: columnID.name, T.self, order: order)
    }

    public func sorted<T0, T1>(on columnID0: ColumnID<T0>, _ columnID1: ColumnID<T1>, order: Order = .ascending) -> DataFrame
        where T0: Comparable, T1: Comparable {
        let b = base
        let c0 = b[columnID0]
        let c1 = b[columnID1]
        return b._gather(_tdStableSorted(_tdRowIndices) { i, j in
            if _tdOptOrdered(c0[i], c0[j], order) { return true }
            if _tdOptOrdered(c0[j], c0[i], order) { return false }
            return _tdOptOrdered(c1[i], c1[j], order)
        })
    }

    public func sorted<T0, T1, T2>(on columnID0: ColumnID<T0>, _ columnID1: ColumnID<T1>, _ columnID2: ColumnID<T2>,
                                   order: Order = .ascending) -> DataFrame where T0: Comparable, T1: Comparable, T2: Comparable {
        let b = base
        let c0 = b[columnID0]
        let c1 = b[columnID1]
        let c2 = b[columnID2]
        return b._gather(_tdStableSorted(_tdRowIndices) { i, j in
            if _tdOptOrdered(c0[i], c0[j], order) { return true }
            if _tdOptOrdered(c0[j], c0[i], order) { return false }
            if _tdOptOrdered(c1[i], c1[j], order) { return true }
            if _tdOptOrdered(c1[j], c1[i], order) { return false }
            return _tdOptOrdered(c2[i], c2[j], order)
        })
    }

    /// nil vai para o fim
    public func sorted<T>(on columnName: String, _ type: T.Type, by areInIncreasingOrder: (T, T) throws -> Bool) rethrows -> DataFrame {
        let b = base
        let c = b[columnName, T.self]
        return b._gather(try _tdStableSorted(_tdRowIndices) { i, j in
            switch (c[i], c[j]) {
            case let (x?, y?): return try areInIncreasingOrder(x, y)
            case (_?, nil): return true
            default: return false
            }
        })
    }

    public func sorted<T>(on columnID: ColumnID<T>, by areInIncreasingOrder: (T, T) throws -> Bool) rethrows -> DataFrame {
        try sorted(on: columnID.name, T.self, by: areInIncreasingOrder)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    internal mutating func _keepAliases(_ f: (DataFrame) -> DataFrame) {
        let a = _aliases
        self = f(self)
        _aliases = a
    }

    public mutating func sort(on columnName: String, order: Order = .ascending) {
        _keepAliases { $0.sorted(on: columnName, order: order) }
    }

    public mutating func sort<T>(on columnName: String, _ type: T.Type, order: Order = .ascending) where T: Comparable {
        _keepAliases { $0.sorted(on: columnName, T.self, order: order) }
    }

    public mutating func sort<T>(on columnID: ColumnID<T>, order: Order = .ascending) where T: Comparable {
        _keepAliases { $0.sorted(on: columnID, order: order) }
    }

    public mutating func sort<T0, T1>(on columnID0: ColumnID<T0>, _ columnID1: ColumnID<T1>, order: Order = .ascending)
        where T0: Comparable, T1: Comparable {
        _keepAliases { $0.sorted(on: columnID0, columnID1, order: order) }
    }

    public mutating func sort<T0, T1, T2>(on columnID0: ColumnID<T0>, _ columnID1: ColumnID<T1>, _ columnID2: ColumnID<T2>,
                                          order: Order = .ascending) where T0: Comparable, T1: Comparable, T2: Comparable {
        _keepAliases { $0.sorted(on: columnID0, columnID1, columnID2, order: order) }
    }

    public mutating func sort<T>(on columnID: ColumnID<T>, by areInIncreasingOrder: (T, T) throws -> Bool) rethrows {
        let a = _aliases
        self = try sorted(on: columnID, by: areInIncreasingOrder)
        _aliases = a
    }

    public mutating func sort<T>(on columnName: String, _ type: T.Type, by areInIncreasingOrder: (T, T) throws -> Bool) rethrows {
        let a = _aliases
        self = try sorted(on: columnName, T.self, by: areInIncreasingOrder)
        _aliases = a
    }
}

// MARK: - junções

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    /// junção pelas chaves; nas colunas com o mesmo nome dos dois lados, os nomes ganham "left." e "right."
    internal func _tdJoin<R: DataFrameProtocol>(_ other: R, _ leftName: String, _ rightName: String, _ kind: JoinKind) -> DataFrame {
        let L = _tdMaterialize()
        let Rf = other._tdMaterialize()
        let lk = L[leftName]
        let rk = Rf[rightName]
        var map: [AnyHashable: [Int]] = [:]
        for j in 0..<rk.count {
            if let v = rk[j] { map[_tdHashable(v), default: []].append(j) }
        }
        var li: [Int] = []
        var ri: [Int] = []
        var matched = Set<Int>()
        for i in 0..<lk.count {
            if let v = lk[i], let js = map[_tdHashable(v)] {
                for j in js {
                    li.append(i)
                    ri.append(j)
                    matched.insert(j)
                }
            } else if kind == .left || kind == .full {
                li.append(i)
                ri.append(-1)
            }
        }
        if kind == .right || kind == .full {
            for j in 0..<rk.count where !matched.contains(j) {
                li.append(-1)
                ri.append(j)
            }
        }
        let leftNames = Set(L._columns.map { $0.name })
        let rightNames = Set(Rf._columns.map { $0.name }).subtracting([rightName])
        var cols: [AnyColumn] = []
        for c in L._columns {
            var g = c._box.gather(li)
            if c.name == leftName {
                if rk.wrappedElementType == c.wrappedElementType {
                    for k in 0..<li.count where li[k] < 0 { g._box.setValue(rk[ri[k]], at: k) }
                }
            } else if rightNames.contains(c.name) {
                g.name = "left." + c.name
            }
            cols.append(g)
        }
        for c in Rf._columns where c.name != rightName {
            var g = c._box.gather(ri)
            if leftNames.contains(c.name) { g.name = "right." + c.name }
            cols.append(g)
        }
        return DataFrame(_columns: cols)
    }

    public func joined<R>(_ other: R, on columnName: String, kind: JoinKind = .inner) -> DataFrame where R: DataFrameProtocol {
        _tdJoin(other, columnName, columnName, kind)
    }

    public func joined<R, T>(_ other: R, on columnID: ColumnID<T>, kind: JoinKind = .inner) -> DataFrame
        where R: DataFrameProtocol, T: Hashable {
        _tdJoin(other, columnID.name, columnID.name, kind)
    }

    public func joined<R>(_ other: R, on columnNames: (left: String, right: String), kind: JoinKind = .inner) -> DataFrame
        where R: DataFrameProtocol {
        _tdJoin(other, columnNames.left, columnNames.right, kind)
    }

    public func joined<R, T>(_ other: R, on columnIDs: (left: ColumnID<T>, right: ColumnID<T>), kind: JoinKind = .inner) -> DataFrame
        where R: DataFrameProtocol, T: Hashable {
        _tdJoin(other, columnIDs.left.name, columnIDs.right.name, kind)
    }
}

// MARK: - combinar e explodir colunas

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    /// tira as colunas de origem e põe a nova no lugar da primeira delas
    internal mutating func _replaceColumns(_ names: [String], with column: AnyColumn) {
        let idx = names.map { _index($0) }
        let pos = idx.min() ?? _columns.count
        for i in Set(idx).sorted(by: >) { _columns.remove(at: i) }
        precondition(indexOfColumn(column.name) == nil || names.contains(column.name),
                     "DataFrame: já existe uma coluna '\(column.name)'")
        _columns.insert(column, at: Swift.min(pos, _columns.count))
    }

    public mutating func combineColumns<E1, E2, R>(_ columnName1: String, _ columnName2: String, into newColumnName: String,
                                                   transform: (E1?, E2?) throws -> R?) rethrows {
        let a = self[columnName1, E1.self]
        let b = self[columnName2, E2.self]
        var out = Column<R>(name: newColumnName, capacity: a.count)
        for i in 0..<a.count { out._appendOptional(try transform(a[i], b[i])) }
        _replaceColumns([columnName1, columnName2], with: out.eraseToAnyColumn())
    }

    public mutating func combineColumns<E1, E2, R>(_ columnID1: ColumnID<E1>, _ columnID2: ColumnID<E2>, into newColumnName: String,
                                                   transform: (E1?, E2?) throws -> R?) rethrows {
        try combineColumns(columnID1.name, columnID2.name, into: newColumnName, transform: transform)
    }

    public mutating func combineColumns<E1, E2, E3, R>(_ columnName1: String, _ columnName2: String, _ columnName3: String,
                                                       into newColumnName: String, transform: (E1?, E2?, E3?) throws -> R?) rethrows {
        let a = self[columnName1, E1.self]
        let b = self[columnName2, E2.self]
        let c = self[columnName3, E3.self]
        var out = Column<R>(name: newColumnName, capacity: a.count)
        for i in 0..<a.count { out._appendOptional(try transform(a[i], b[i], c[i])) }
        _replaceColumns([columnName1, columnName2, columnName3], with: out.eraseToAnyColumn())
    }

    public mutating func combineColumns<E1, E2, E3, R>(_ columnID1: ColumnID<E1>, _ columnID2: ColumnID<E2>, _ columnID3: ColumnID<E3>,
                                                       into newColumnName: String, transform: (E1?, E2?, E3?) throws -> R?) rethrows {
        try combineColumns(columnID1.name, columnID2.name, columnID3.name, into: newColumnName, transform: transform)
    }

    /// uma linha por elemento da coleção; coleção vazia ou nil ficam numa linha com nil
    public func explodingColumn<T>(_ name: String, _ type: T.Type) -> DataFrame where T: Collection {
        let ci = _index(name)
        let c = _columns[ci].assumingType(T.self)
        var src: [Int] = []
        var out = Column<T.Element>(name: c.name, capacity: c.count)
        for i in 0..<c.count {
            if let coll = c[i], !coll.isEmpty {
                for e in coll {
                    src.append(i)
                    out._appendOptional(e)
                }
            } else {
                src.append(i)
                out._appendOptional(nil)
            }
        }
        var cols = _columns.map { $0._box.gather(src) }
        cols[ci] = out.eraseToAnyColumn()
        var r = DataFrame(_columns: cols)
        r._aliases = _aliases
        return r
    }

    public func explodingColumn<T>(_ id: ColumnID<T>) -> DataFrame where T: Collection {
        explodingColumn(id.name, T.self)
    }

    public mutating func explodeColumn<T>(_ id: ColumnID<T>) where T: Collection {
        self = explodingColumn(id.name, T.self)
    }

    public mutating func explodeColumn<T>(_ name: String, _ type: T.Type) where T: Collection {
        self = explodingColumn(name, T.self)
    }
}

// MARK: - codificar e decodificar colunas

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column {
    public func decoded<T, Decoder>(_ type: T.Type, using decoder: Decoder) throws -> Column<T>
        where WrappedElement == Decoder.Input, T: Decodable, Decoder: Combine.TopLevelDecoder {
        var out = Column<T>(name: name, capacity: count)
        for i in 0..<count {
            guard let v = self[i] else {
                out._appendOptional(nil)
                continue
            }
            do {
                out._appendOptional(try decoder.decode(T.self, from: v))
            } catch let e as DecodingError {
                throw ColumnDecodingError(columnName: name, rowIndex: i, decodingError: e)
            }
        }
        return out
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumn {
    public func decoded<T, Decoder>(_ type: T.Type, using decoder: Decoder) throws -> AnyColumn
        where T: Decodable, Decoder: Combine.TopLevelDecoder {
        try assumingType(Decoder.Input.self).decoded(T.self, using: decoder).eraseToAnyColumn()
    }

    public mutating func decode<T, Decoder>(_ type: T.Type, using decoder: Decoder) throws
        where T: Decodable, Decoder: Combine.TopLevelDecoder {
        self = try decoded(T.self, using: decoder)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public mutating func decode<T, Decoder>(_ type: T.Type, inColumn columnName: String, using decoder: Decoder) throws
        where T: Decodable, Decoder: Combine.TopLevelDecoder {
        let i = _index(columnName)
        _columns[i] = try _columns[i].decoded(T.self, using: decoder)
    }

    public mutating func decode<T, Decoder>(_ type: T.Type, inColumn id: ColumnID<Decoder.Input>, using decoder: Decoder) throws
        where T: Decodable, Decoder: Combine.TopLevelDecoder {
        try decode(T.self, inColumn: id.name, using: decoder)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: Encodable {
    public func encoded<Encoder>(using encoder: Encoder) throws -> Column<Encoder.Output> where Encoder: Combine.TopLevelEncoder {
        var out = Column<Encoder.Output>(name: name, capacity: count)
        for i in 0..<count {
            guard let v = self[i] else {
                out._appendOptional(nil)
                continue
            }
            do {
                out._appendOptional(try encoder.encode(v))
            } catch let e as EncodingError {
                throw ColumnEncodingError(columnName: name, rowIndex: i, encodingError: e)
            }
        }
        return out
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumn {
    public func encoded<T, Encoder>(_ type: T.Type, using encoder: Encoder) throws -> AnyColumn
        where T: Encodable, Encoder: Combine.TopLevelEncoder {
        try assumingType(T.self).encoded(using: encoder).eraseToAnyColumn()
    }

    public mutating func encode<T, Encoder>(_ type: T.Type, using encoder: Encoder) throws
        where T: Encodable, Encoder: Combine.TopLevelEncoder {
        self = try encoded(T.self, using: encoder)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public mutating func encodeColumn<T, Encoder>(_ columnName: String, _ type: T.Type, using encoder: Encoder) throws
        where T: Encodable, Encoder: Combine.TopLevelEncoder {
        let i = _index(columnName)
        _columns[i] = try _columns[i].encoded(T.self, using: encoder)
    }

    public mutating func encodeColumn<T, Encoder>(_ id: ColumnID<T>, using encoder: Encoder) throws
        where T: Encodable, Encoder: Combine.TopLevelEncoder {
        try encodeColumn(id.name, T.self, using: encoder)
    }
}

// MARK: - resumo

/// um DataFrame com uma linha por coluna: estatísticas numéricas para as colunas numéricas e moda e contagem de
/// valores distintos para as demais
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdSummarize(_ columns: [AnyColumnSlice]) -> DataFrame {
    var names = Column<String>(SummaryColumnIDs.columnName, capacity: columns.count)
    var mean = Column<Double>(SummaryColumnIDs.mean, capacity: columns.count)
    var std = Column<Double>(SummaryColumnIDs.standardDeviation, capacity: columns.count)
    var mn = Column<Double>(SummaryColumnIDs.minimum, capacity: columns.count)
    var q1 = Column<Double>(SummaryColumnIDs.firstQuartile, capacity: columns.count)
    var med = Column<Double>(SummaryColumnIDs.median, capacity: columns.count)
    var q3 = Column<Double>(SummaryColumnIDs.thirdQuartile, capacity: columns.count)
    var mx = Column<Double>(SummaryColumnIDs.maximum, capacity: columns.count)
    var mode = Column<[Any]>(SummaryColumnIDs.mode, capacity: columns.count)
    var uniq = Column<Int>(SummaryColumnIDs.uniqueCount, capacity: columns.count)
    var none = Column<Int>(SummaryColumnIDs.noneCount, capacity: columns.count)
    var some = Column<Int>(SummaryColumnIDs.someCount, capacity: columns.count)
    for c in columns {
        names.append(c.name)
        var vals: [Any?] = []
        vals.reserveCapacity(c.count)
        for v in c { vals.append(v) }
        if _tdIsNumericType(c.wrappedElementType) {
            let s = _tdNumericSummary(vals.map { $0.flatMap(_tdDouble) })
            mean.append(s.someCount > 0 ? s.mean : nil)
            std.append(s.someCount > 1 ? s.standardDeviation : nil)
            mn.append(s.someCount > 0 ? s.min : nil)
            q1.append(s.someCount > 0 ? s.firstQuartile : nil)
            med.append(s.someCount > 0 ? s.median : nil)
            q3.append(s.someCount > 0 ? s.thirdQuartile : nil)
            mx.append(s.someCount > 0 ? s.max : nil)
            mode.append(nil as [Any]?)
            uniq.append(nil as Int?)
            none.append(s.noneCount)
            some.append(s.someCount)
        } else {
            let s = c.summary()
            mean.append(nil as Double?)
            std.append(nil as Double?)
            mn.append(nil as Double?)
            q1.append(nil as Double?)
            med.append(nil as Double?)
            q3.append(nil as Double?)
            mx.append(nil as Double?)
            mode.append(s.mode)
            uniq.append(s.uniqueCount)
            none.append(s.noneCount)
            some.append(s.someCount)
        }
    }
    var out = DataFrame()
    out.append(column: names)
    out.append(column: mean)
    out.append(column: std)
    out.append(column: mn)
    out.append(column: q1)
    out.append(column: med)
    out.append(column: q3)
    out.append(column: mx)
    out.append(column: mode)
    out.append(column: uniq)
    out.append(column: none)
    out.append(column: some)
    return out
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public func summary() -> DataFrame {
        _tdSummarize(self[0..<_rowCount].columns)
    }

    public func summary(of columnNames: String...) -> DataFrame {
        _tdSummarize(self[0..<_rowCount].selecting(columnNames: columnNames).columns)
    }

    public func summary(ofColumns columnIndices: Int...) -> DataFrame {
        let all = self[0..<_rowCount].columns
        return _tdSummarize(columnIndices.map { all[$0] })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Slice {
    public func summary() -> DataFrame {
        _tdSummarize(columns)
    }

    public func summary(of columnNames: String...) -> DataFrame {
        _tdSummarize(selecting(columnNames: columnNames).columns)
    }

    public func summary(ofColumns columnIndices: Int...) -> DataFrame {
        let all = columns
        return _tdSummarize(columnIndices.map { all[$0] })
    }
}
