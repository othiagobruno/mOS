// mOS — overlay Foundation: o resto da API Swift do IndexSet da Apple (Foundation.swiftinterface do SDK) sobre o
// IndexSet de faixas de IndexSet.swift: busca do vizinho, contagem e interseção por faixa, as formas genéricas com
// RangeExpression, Codable, a fatia por índices e a ponte com o RangeSet da biblioteca padrão.

extension IndexSet.Index: CustomStringConvertible {
    public var description: String { "index \(value) in a range of \(rangeIndex)" }
    public static func > (lhs: IndexSet.Index, rhs: IndexSet.Index) -> Bool { lhs.value > rhs.value }
    public static func >= (lhs: IndexSet.Index, rhs: IndexSet.Index) -> Bool { lhs.value >= rhs.value }
    public static func <= (lhs: IndexSet.Index, rhs: IndexSet.Index) -> Bool { lhs.value <= rhs.value }
}

extension IndexSet {
    internal static func _range<R: RangeExpression>(_ r: R) -> Range<Int> where R.Bound == Int {
        // a mesma conversão da Apple: as faixas abertas valem de Int.min a Int.max
        r.relative(to: Int.min..<Int.max)
    }
    internal static func _range(_ r: ClosedRange<Int>) -> Range<Int> {
        r.upperBound == Int.max ? r.lowerBound..<Int.max : r.lowerBound..<(r.upperBound + 1)
    }

    public func formIndex(after i: inout Index) { i = index(after: i) }
    public func formIndex(before i: inout Index) { i = index(before: i) }

    public subscript(bounds: Range<Index>) -> Slice<IndexSet> { Slice(base: self, bounds: bounds) }

    public init<R: RangeExpression>(integersIn range: R) where R.Bound == Int {
        self.init(integersIn: IndexSet._range(range))
    }

    @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, *)
    public init?(integersIn indices: RangeSet<Int>) {
        self.init()
        for r in indices.ranges { _add(r) }
    }

    public mutating func removeAll() { _ranges.removeAll() }

    // MARK: vizinhos

    public func integerGreaterThan(_ integer: Int) -> Int? {
        for r in _ranges where r.upperBound - 1 > integer { return Swift.max(r.lowerBound, integer + 1) }
        return nil
    }
    public func integerGreaterThanOrEqualTo(_ integer: Int) -> Int? {
        for r in _ranges where r.upperBound - 1 >= integer { return Swift.max(r.lowerBound, integer) }
        return nil
    }
    public func integerLessThan(_ integer: Int) -> Int? {
        for r in _ranges.reversed() where r.lowerBound < integer { return Swift.min(r.upperBound - 1, integer - 1) }
        return nil
    }
    public func integerLessThanOrEqualTo(_ integer: Int) -> Int? {
        for r in _ranges.reversed() where r.lowerBound <= integer { return Swift.min(r.upperBound - 1, integer) }
        return nil
    }

    // MARK: faixas

    /// os índices de coleção que cobrem os inteiros de `range` presentes no conjunto
    public func indexRange(in range: Range<Int>) -> Range<Index> {
        guard !range.isEmpty, let lo = integerGreaterThanOrEqualTo(range.lowerBound), lo < range.upperBound,
              let hi = integerLessThan(range.upperBound), hi >= lo else { return startIndex..<startIndex }
        let li = _ranges.firstIndex { $0.contains(lo) }!
        let hiIdx = Index(value: hi, rangeIndex: _ranges.firstIndex { $0.contains(hi) }!)
        return Index(value: lo, rangeIndex: li)..<index(after: hiIdx)
    }
    public func indexRange<R: RangeExpression>(in range: R) -> Range<Index> where R.Bound == Int {
        indexRange(in: IndexSet._range(range))
    }

    public func count(in range: Range<Int>) -> Int {
        _ranges.reduce(0) { n, r in
            let lo = Swift.max(r.lowerBound, range.lowerBound), hi = Swift.min(r.upperBound, range.upperBound)
            return n + Swift.max(0, hi - lo)
        }
    }
    public func count<R: RangeExpression>(in range: R) -> Int where R.Bound == Int { count(in: IndexSet._range(range)) }

    public func intersects(integersIn range: Range<Int>) -> Bool { count(in: range) > 0 }
    public func intersects<R: RangeExpression>(integersIn range: R) -> Bool where R.Bound == Int {
        intersects(integersIn: IndexSet._range(range))
    }

    public func contains(integersIn indexSet: IndexSet) -> Bool { indexSet._ranges.allSatisfy { contains(integersIn: $0) } }
    public func contains<R: RangeExpression>(integersIn range: R) -> Bool where R.Bound == Int {
        contains(integersIn: IndexSet._range(range))
    }

    public mutating func insert<R: RangeExpression>(integersIn range: R) where R.Bound == Int { _add(IndexSet._range(range)) }
    public mutating func remove(integersIn range: ClosedRange<Int>) { _remove(IndexSet._range(range)) }

    public func rangeView<R: RangeExpression>(of range: R) -> RangeView where R.Bound == Int {
        rangeView(of: IndexSet._range(range))
    }

    public func filteredIndexSet(in range: ClosedRange<Int>, includeInteger: (Int) throws -> Bool) rethrows -> IndexSet {
        try filteredIndexSet(in: IndexSet._range(range), includeInteger: includeInteger)
    }

    public static func _getObjectiveCType() -> Any.Type { NSIndexSet.self }
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension IndexSet: Codable {
    // a forma da Apple: um contêiner com chave "indexes", que leva um vetor de [início, tamanho]
    private enum CodingKeys: Int, CodingKey { case indexes }
    private enum RangeKeys: Int, CodingKey { case location, length }

    public init(from decoder: any Decoder) throws {
        self.init()
        let c = try decoder.container(keyedBy: CodingKeys.self)
        var arr = try c.nestedUnkeyedContainer(forKey: .indexes)
        while !arr.isAtEnd {
            let r = try arr.nestedContainer(keyedBy: RangeKeys.self)
            let loc = try r.decode(Int.self, forKey: .location)
            let len = try r.decode(Int.self, forKey: .length)
            _add(loc..<(loc + len))
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        var arr = c.nestedUnkeyedContainer(forKey: .indexes)
        for r in _ranges {
            var e = arr.nestedContainer(keyedBy: RangeKeys.self)
            try e.encode(r.lowerBound, forKey: .location)
            try e.encode(r.count, forKey: .length)
        }
    }
}

@available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, *)
extension RangeSet where Bound == Int {
    public init(_ indices: IndexSet) { self.init(indices.rangeView.map { $0 }) }
}

extension NSIndexSet: _HasCustomAnyHashableRepresentation {
    @nonobjc public func _toCustomAnyHashable() -> AnyHashable? { AnyHashable(IndexSet._unconditionallyBridgeFromObjectiveC(self)) }
}

extension NSIndexSet {
    @_alwaysEmitIntoClient @nonobjc public var underestimatedCount: Int { IndexSet._unconditionallyBridgeFromObjectiveC(self).count }
}
