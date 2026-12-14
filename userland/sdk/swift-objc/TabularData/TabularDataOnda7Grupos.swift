// mOS — overlay Swift do TabularData: os agrupamentos de linhas (RowGrouping e as funções grouped), as agregações
// (counts, sums, means, quantiles, minimums, maximums, aggregated), os resumos por grupo (GroupSummaries) e a
// divisão aleatória dos grupos. Cada grupo guarda os índices das suas linhas num DataFrame-base; a chave nil é um
// grupo como os outros.
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - chave de vários valores

/// a chave dos agrupamentos por várias colunas: os valores comparáveis e os valores originais (para as colunas de chave)
internal struct _TDGroupKey: Hashable, CustomStringConvertible {
    var values: [AnyHashable?]
    var raw: [Any?]

    static func == (a: _TDGroupKey, b: _TDGroupKey) -> Bool { a.values == b.values }
    func hash(into hasher: inout Hasher) { hasher.combine(values) }

    var description: String {
        "(" + raw.map { $0.map { String(describing: $0) } ?? "nil" }.joined(separator: ", ") + ")"
    }
}

// MARK: - RowGrouping

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct RowGrouping<GroupingKey>: RowGroupingProtocol where GroupingKey: Hashable {
    internal var _base: DataFrame
    internal var _keys: [GroupingKey?]
    internal var _groups: [[Int]]
    internal var _keyColumnName: String
    /// as colunas de chave do resultado das agregações (uma, ou uma por coluna nos agrupamentos por várias)
    internal var _keyColumns: ([GroupingKey?]) -> [AnyColumn]

    internal init(_base: DataFrame, _keys: [GroupingKey?], _groups: [[Int]], _keyColumnName: String,
                  _keyColumns: (([GroupingKey?]) -> [AnyColumn])? = nil) {
        self._base = _base
        self._keys = _keys
        self._groups = _groups
        self._keyColumnName = _keyColumnName
        let n = _keyColumnName
        self._keyColumns = _keyColumns ?? { keys in [Column<GroupingKey>(name: n, contents: keys).eraseToAnyColumn()] }
    }

    /// agrupa as linhas dadas pela chave de cada uma (na ordem em que as chaves aparecem)
    internal init(_base: DataFrame, rows: [Int], keyColumnName: String, key: (Int) -> GroupingKey?,
                  keyColumns: (([GroupingKey?]) -> [AnyColumn])? = nil) {
        var position: [GroupingKey?: Int] = [:]
        var keys: [GroupingKey?] = []
        var groups: [[Int]] = []
        for i in rows {
            let k = key(i)
            if let p = position[k] {
                groups[p].append(i)
            } else {
                position[k] = keys.count
                keys.append(k)
                groups.append([i])
            }
        }
        self.init(_base: _base, _keys: keys, _groups: groups, _keyColumnName: keyColumnName, _keyColumns: keyColumns)
    }

    internal func _with(_base: DataFrame, _keys: [GroupingKey?], _groups: [[Int]]) -> RowGrouping<GroupingKey> {
        var r = self
        r._base = _base
        r._keys = _keys
        r._groups = _groups
        return r
    }

    internal func _slice(_ g: Int) -> DataFrame.Slice {
        DataFrame.Slice(_base: _base, _ranges: _tdRanges(fromSorted: _groups[g]))
    }

    /// o grupo cuja chave é igual aos valores dados (um valor; ou um por coluna nos agrupamentos por várias)
    internal func _groupIndex(_ keys: [Any?]) -> Int? {
        let wanted = keys.map { _tdHashableOpt($0) }
        for i in 0..<_keys.count {
            if let k = _keys[i] as? _TDGroupKey {
                if k.values == wanted { return i }
            } else if wanted.count == 1 {
                if _keys[i].map({ AnyHashable($0) }) == wanted[0] { return i }
            }
        }
        return nil
    }

    public var description: String {
        counts(order: nil).description
    }

    public init<D>(groups: [(GroupingKey?, D)], groupKeysColumnName: String) where D: DataFrameProtocol {
        var base = DataFrame()
        var keys: [GroupingKey?] = []
        var gs: [[Int]] = []
        var offset = 0
        var first = true
        for (k, d) in groups {
            let m = d._tdMaterialize()
            if first {
                base = m
                first = false
            } else {
                base.append(rowsOf: m)
            }
            keys.append(k)
            gs.append(Array(offset..<(offset + m._rowCount)))
            offset += m._rowCount
        }
        self.init(_base: base, _keys: keys, _groups: gs, _keyColumnName: groupKeysColumnName)
    }

    public func counts(order: Order? = nil) -> DataFrame {
        var out = DataFrame(_columns: _keyColumns(_keys))
        out.append(column: Column<Int>(name: "count", contents: _groups.map { $0.count }))
        if let o = order { return out.sorted(on: "count", Int.self, order: o) }
        return out
    }

    public func aggregated<Element, Result>(on columnNames: [String], naming: (String) -> String,
                                            transform: (DiscontiguousColumnSlice<Element>) throws -> Result?) rethrows -> DataFrame {
        var out = DataFrame(_columns: _keyColumns(_keys))
        for n in columnNames {
            let col = _base[n, Element.self]
            var res = Column<Result>(name: naming(n), capacity: _groups.count)
            for g in _groups {
                res._appendOptional(try transform(DiscontiguousColumnSlice(column: col, ranges: _tdRanges(fromSorted: g))))
            }
            out.append(column: res)
        }
        return out
    }

    public func ungrouped() -> DataFrame {
        _base._gather(_groups.flatMap { $0 })
    }

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    public func filter(_ isIncluded: (DataFrame.Slice) throws -> Bool) rethrows -> RowGrouping<GroupingKey> {
        var keys: [GroupingKey?] = []
        var gs: [[Int]] = []
        for g in 0..<_groups.count {
            if try isIncluded(_slice(g)) {
                keys.append(_keys[g])
                gs.append(_groups[g])
            }
        }
        return _with(_base: _base, _keys: keys, _groups: gs)
    }

    public func mapGroups(_ transform: (DataFrame.Slice) throws -> DataFrame) rethrows -> RowGrouping<GroupingKey> {
        var base = DataFrame()
        var gs: [[Int]] = []
        var offset = 0
        for g in 0..<_groups.count {
            let m = try transform(_slice(g))
            if g == 0 { base = m } else { base.append(rowsOf: m) }
            gs.append(Array(offset..<(offset + m._rowCount)))
            offset += m._rowCount
        }
        return _with(_base: base, _keys: _keys, _groups: gs)
    }

    public subscript(keys: Any?...) -> DataFrame.Slice? {
        guard let g = _groupIndex(keys) else { return nil }
        return _slice(g)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension RowGrouping {
    /// divide as linhas de cada grupo na proporção pedida; os dois agrupamentos têm as mesmas chaves
    public func randomSplit(by proportion: Double, seed: Int? = nil) -> (RowGrouping<GroupingKey>, RowGrouping<GroupingKey>) {
        precondition(proportion >= 0 && proportion <= 1, "RowGrouping: a proporção tem de estar entre 0 e 1")
        var sys = SystemRandomNumberGenerator()
        var seeded = _TDSeededGenerator(seed: seed ?? 0)
        var a: [[Int]] = []
        var b: [[Int]] = []
        for g in _groups {
            var x = g
            if seed != nil { x.shuffle(using: &seeded) } else { x.shuffle(using: &sys) }
            let n = Int((proportion * Double(x.count)).rounded())
            a.append(Array(x.prefix(n)).sorted())
            b.append(Array(x.dropFirst(n)).sorted())
        }
        return (_with(_base: _base, _keys: _keys, _groups: a), _with(_base: _base, _keys: _keys, _groups: b))
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension RowGrouping {
    /// agrupa pela unidade de tempo das datas da coluna (o componente do calendário atual)
    public init<D>(frame: D, columnName: String, timeUnit: Calendar.Component) where GroupingKey == Int, D: DataFrameProtocol {
        let b = frame.base
        let c = b[columnName, Date.self]
        let cal = Calendar.current
        self.init(_base: b, rows: frame._tdRowIndices, keyColumnName: columnName,
                  key: { i in c[i].map { cal.component(timeUnit, from: $0) } })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension RowGrouping: RandomAccessCollection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { _keys.count }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }
    public var count: Int { _keys.count }

    public subscript(position: Int) -> (key: GroupingKey?, group: DataFrame.Slice) {
        (key: _keys[position], group: _slice(position))
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Element = (key: GroupingKey?, group: DataFrame.Slice)
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Index = Int
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Indices = Range<Int>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias Iterator = IndexingIterator<RowGrouping<GroupingKey>>
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public typealias SubSequence = Slice<RowGrouping<GroupingKey>>
}

// MARK: - resumos por grupo

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal struct _TDGroupSummaries: GroupSummaries {
    var keyName: String
    var labels: [String]
    var frames: [DataFrame]
    var lookup: ([Any?]) -> Int?

    subscript(keys: Any?...) -> DataFrame? {
        lookup(keys).map { frames[$0] }
    }

    var description: String { description(options: FormattingOptions()) }

    func description(options: FormattingOptions) -> String {
        var out = ""
        for i in 0..<frames.count {
            out += "\(keyName): \(labels[i])\n"
            out += frames[i].description(options: options)
            out += "\n"
        }
        return out
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension RowGrouping {
    public func summary() -> any GroupSummaries {
        summary(of: _base._columns.map { $0.name })
    }

    public func summary(of columnNames: [String]) -> any GroupSummaries {
        var frames: [DataFrame] = []
        for g in 0..<_groups.count { frames.append(_slice(g).selecting(columnNames: columnNames).summary()) }
        let me = self
        return _TDGroupSummaries(keyName: _keyColumnName,
                                 labels: _keys.map { $0.map { String(describing: $0) } ?? "nil" },
                                 frames: frames, lookup: { me._groupIndex($0) })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension RowGroupingProtocol {
    public func summary(of columnNames: String...) -> any GroupSummaries {
        summary(of: columnNames)
    }
}

// MARK: - agregações prontas

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension RowGroupingProtocol {
    public func counts() -> DataFrame {
        counts(order: nil)
    }

    public func sums<N>(_ columnName: String, _ type: N.Type, order: Order? = nil) -> DataFrame where N: AdditiveArithmetic, N: Comparable {
        let n = "\(columnName)_sum"
        let df = aggregated(on: [columnName], naming: { _ in n }, transform: { (s: DiscontiguousColumnSlice<N>) -> N? in s.sum() })
        if let o = order { return df.sorted(on: n, N.self, order: o) }
        return df
    }

    public func sums<N>(_ columnID: ColumnID<N>, order: Order? = nil) -> DataFrame where N: AdditiveArithmetic, N: Comparable {
        sums(columnID.name, N.self, order: order)
    }

    public func means<N>(_ columnName: String, _ type: N.Type, order: Order? = nil) -> DataFrame where N: FloatingPoint {
        let n = "\(columnName)_mean"
        let df = aggregated(on: [columnName], naming: { _ in n }, transform: { (s: DiscontiguousColumnSlice<N>) -> N? in s.mean() })
        if let o = order { return df.sorted(on: n, N.self, order: o) }
        return df
    }

    public func means<N>(_ columnID: ColumnID<N>, order: Order? = nil) -> DataFrame where N: FloatingPoint {
        means(columnID.name, N.self, order: order)
    }

    public func quantiles<N>(_ columnName: String, _ type: N.Type, quantile: N, order: Order? = nil) -> DataFrame
        where N: BinaryFloatingPoint {
        let n = "\(columnName)_quantile"
        let df = aggregated(on: [columnName], naming: { _ in n }, transform: { (s: DiscontiguousColumnSlice<N>) -> N? in
            let xs = (_tdPresent(s) as [N]).sorted()
            return xs.isEmpty ? nil : _tdQuantile(xs, quantile)
        })
        if let o = order { return df.sorted(on: n, N.self, order: o) }
        return df
    }

    public func quantiles<N>(_ columnID: ColumnID<N>, quantile: N, order: Order? = nil) -> DataFrame where N: BinaryFloatingPoint {
        quantiles(columnID.name, N.self, quantile: quantile, order: order)
    }

    public func minimums<N>(_ columnName: String, _ type: N.Type, order: Order? = nil) -> DataFrame where N: Comparable {
        let n = "\(columnName)_minimum"
        let df = aggregated(on: [columnName], naming: { _ in n }, transform: { (s: DiscontiguousColumnSlice<N>) -> N? in s.min() })
        if let o = order { return df.sorted(on: n, N.self, order: o) }
        return df
    }

    public func minimums<N>(_ columnID: ColumnID<N>, order: Order? = nil) -> DataFrame where N: Comparable {
        minimums(columnID.name, N.self, order: order)
    }

    public func maximums<N>(_ columnName: String, _ type: N.Type, order: Order? = nil) -> DataFrame where N: Comparable {
        let n = "\(columnName)_maximum"
        let df = aggregated(on: [columnName], naming: { _ in n }, transform: { (s: DiscontiguousColumnSlice<N>) -> N? in s.max() })
        if let o = order { return df.sorted(on: n, N.self, order: o) }
        return df
    }

    public func maximums<N>(_ columnID: ColumnID<N>, order: Order? = nil) -> DataFrame where N: Comparable {
        maximums(columnID.name, N.self, order: order)
    }

    public func aggregated<Element, Result>(on columnNames: String..., naming: (String) -> String,
                                            transform: (DiscontiguousColumnSlice<Element>) throws -> Result?) rethrows -> DataFrame {
        try aggregated(on: columnNames, naming: naming, transform: transform)
    }

    public func aggregated<Element, Result>(on columnID: ColumnID<Element>, into aggregatedColumnName: String? = nil,
                                            transform: (DiscontiguousColumnSlice<Element>) throws -> Result) rethrows -> DataFrame {
        try aggregated(on: [columnID.name], naming: { aggregatedColumnName ?? $0 },
                       transform: { (s: DiscontiguousColumnSlice<Element>) throws -> Result? in try transform(s) })
    }

    public func randomSplit(by proportion: Double) -> (Self, Self) {
        randomSplit(by: proportion, seed: nil)
    }
}

// MARK: - grouped

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public func grouped(by columnName: String) -> any RowGroupingProtocol {
        _columns[_index(columnName)]._box.grouping(self[0..<_rowCount])
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Slice {
    public func grouped(by columnName: String) -> any RowGroupingProtocol {
        _base._columns[_base._index(columnName)]._box.grouping(self)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    /// agrupamento por várias colunas: chave _TDGroupKey e uma coluna de chave por coluna, do tipo da original
    internal func _tdGroupedByMany(_ names: [String]) -> RowGrouping<_TDGroupKey> {
        let b = base
        let cols = names.map { b[$0] }
        return RowGrouping<_TDGroupKey>(
            _base: b, rows: _tdRowIndices, keyColumnName: names.joined(separator: ", "),
            key: { i in
                let raw = cols.map { $0[i] }
                return _TDGroupKey(values: raw.map { _tdHashableOpt($0) }, raw: raw)
            },
            keyColumns: { keys in
                var out: [AnyColumn] = []
                for (k, c) in cols.enumerated() {
                    var col = c.prototype.makeColumn(capacity: keys.count)
                    for key in keys { col.append(key.flatMap { $0.raw[k] }) }
                    out.append(col)
                }
                return out
            })
    }

    public func grouped<GroupingKey>(by columnID: ColumnID<GroupingKey>) -> RowGrouping<GroupingKey> where GroupingKey: Hashable {
        let b = base
        let c = b[columnID]
        return RowGrouping(_base: b, rows: _tdRowIndices, keyColumnName: columnID.name, key: { c[$0] })
    }

    public func grouped<InputKey, GroupingKey>(by columnName: String, transform: (InputKey?) -> GroupingKey?) -> RowGrouping<GroupingKey>
        where GroupingKey: Hashable {
        let b = base
        let c = b[columnName, InputKey.self]
        return RowGrouping(_base: b, rows: _tdRowIndices, keyColumnName: columnName, key: { transform(c[$0]) })
    }

    public func grouped<InputKey, GroupingKey>(by columnID: ColumnID<InputKey>, transform: (InputKey?) -> GroupingKey?) -> RowGrouping<GroupingKey>
        where GroupingKey: Hashable {
        grouped(by: columnID.name, transform: transform)
    }

    public func grouped(by columnName: String, timeUnit: Calendar.Component) -> RowGrouping<Int> {
        RowGrouping(frame: self, columnName: columnName, timeUnit: timeUnit)
    }

    public func grouped(by columnID: ColumnID<Date>, timeUnit: Calendar.Component) -> RowGrouping<Int> {
        RowGrouping(frame: self, columnName: columnID.name, timeUnit: timeUnit)
    }

    public func grouped(by columnNames: String...) -> some RowGroupingProtocol {
        _tdGroupedByMany(columnNames)
    }

    @_disfavoredOverload public func grouped<T>(by columnIDs: ColumnID<T>...) -> some RowGroupingProtocol where T: Hashable {
        _tdGroupedByMany(columnIDs.map { $0.name })
    }

    public func grouped<T0, T1>(by column0: ColumnID<T0>, _ column1: ColumnID<T1>) -> some RowGroupingProtocol
        where T0: Hashable, T1: Hashable {
        _tdGroupedByMany([column0.name, column1.name])
    }

    public func grouped<T0, T1, T2>(by column0: ColumnID<T0>, _ column1: ColumnID<T1>, _ column2: ColumnID<T2>) -> some RowGroupingProtocol
        where T0: Hashable, T1: Hashable, T2: Hashable {
        _tdGroupedByMany([column0.name, column1.name, column2.name])
    }
}
