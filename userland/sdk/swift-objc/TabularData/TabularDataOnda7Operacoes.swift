// mOS — overlay Swift do TabularData: a aritmética e a comparação elemento a elemento entre colunas e com valores
// (nil de qualquer lado dá nil), as atribuições compostas (+=, -=, *=, /=) e as estatísticas das colunas (min, max,
// argmin, argmax, sum, mean, standardDeviation, numericSummary e summary).
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - auxiliares

/// coluna nova com f aplicado aos pares (as duas coleções têm de ter o mesmo tamanho)
internal func _tdZip<A: Collection, B: Collection, T>(_ a: A, _ b: B, name: String,
                                                      _ f: (A.Element, B.Element) -> T?) -> Column<T> {
    precondition(a.count == b.count, "TabularData: as colunas têm tamanhos diferentes (\(a.count) e \(b.count))")
    var out = Column<T>(name: name, capacity: a.count)
    var ia = a.makeIterator()
    var ib = b.makeIterator()
    while let x = ia.next(), let y = ib.next() {
        out._appendOptional(f(x, y))
    }
    return out
}

/// coluna nova com f aplicado a cada elemento
internal func _tdMap<A: Collection, T>(_ a: A, name: String, _ f: (A.Element) -> T?) -> Column<T> {
    var out = Column<T>(name: name, capacity: a.count)
    for x in a { out._appendOptional(f(x)) }
    return out
}

/// comparação elemento a elemento com um valor
internal func _tdCompare<A: Collection>(_ a: A, _ f: (A.Element) -> Bool) -> [Bool] {
    var out: [Bool] = []
    out.reserveCapacity(a.count)
    for x in a { out.append(f(x)) }
    return out
}

internal func _tdArgExtreme<C: Collection, W>(_ c: C, _ better: (W, W) -> Bool) -> C.Index? where C.Element == W? {
    var bestIndex: C.Index? = nil
    var bestValue: W? = nil
    var i = c.startIndex
    while i != c.endIndex {
        if let v = c[i] {
            if let b = bestValue {
                if better(v, b) {
                    bestIndex = i
                    bestValue = v
                }
            } else {
                bestIndex = i
                bestValue = v
            }
        }
        i = c.index(after: i)
    }
    return bestIndex
}

internal func _tdArgExtremeFilled<C: Collection>(_ c: C, _ better: (C.Element, C.Element) -> Bool) -> C.Index? {
    var bestIndex: C.Index? = nil
    var i = c.startIndex
    while i != c.endIndex {
        if let b = bestIndex {
            if better(c[i], c[b]) { bestIndex = i }
        } else {
            bestIndex = i
        }
        i = c.index(after: i)
    }
    return bestIndex
}

internal func _tdSum<S: Sequence, W: AdditiveArithmetic>(_ s: S) -> W where S.Element == W? {
    var acc = W.zero
    for v in s {
        if let v = v { acc += v }
    }
    return acc
}

internal func _tdPresent<S: Sequence, W>(_ s: S) -> [W] where S.Element == W? {
    var out: [W] = []
    for v in s {
        if let v = v { out.append(v) }
    }
    return out
}

internal func _tdIntDoubles<S: Sequence, I: BinaryInteger>(_ s: S) -> [Double?] where S.Element == I? {
    var out: [Double?] = []
    for v in s { out.append(v.map { Double($0) }) }
    return out
}

internal func _tdFloats<S: Sequence, F>(_ s: S) -> [F?] where S.Element == F? {
    var out: [F?] = []
    for v in s { out.append(v) }
    return out
}

// MARK: - operadores livres entre uma coluna com Optional e uma sem

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func + <L, R>(lhs: L, rhs: R) -> Column<R.Element>
    where L: OptionalColumnProtocol, R: ColumnProtocol, L.WrappedElement: AdditiveArithmetic, L.WrappedElement == R.Element {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> R.Element? in
        guard let x = x else { return nil }
        return x + y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func + <L, R>(lhs: L, rhs: R) -> Column<L.Element>
    where L: ColumnProtocol, R: OptionalColumnProtocol, L.Element: AdditiveArithmetic, L.Element == R.WrappedElement {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> L.Element? in
        guard let y = y else { return nil }
        return x + y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func - <L, R>(lhs: L, rhs: R) -> Column<R.Element>
    where L: OptionalColumnProtocol, R: ColumnProtocol, L.WrappedElement: AdditiveArithmetic, L.WrappedElement == R.Element {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> R.Element? in
        guard let x = x else { return nil }
        return x - y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func - <L, R>(lhs: L, rhs: R) -> Column<L.Element>
    where L: ColumnProtocol, R: OptionalColumnProtocol, L.Element: AdditiveArithmetic, L.Element == R.WrappedElement {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> L.Element? in
        guard let y = y else { return nil }
        return x - y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func * <L, R>(lhs: L, rhs: R) -> Column<R.Element>
    where L: OptionalColumnProtocol, R: ColumnProtocol, L.WrappedElement: Numeric, L.WrappedElement == R.Element {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> R.Element? in
        guard let x = x else { return nil }
        return x * y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func * <L, R>(lhs: L, rhs: R) -> Column<L.Element>
    where L: ColumnProtocol, R: OptionalColumnProtocol, L.Element: Numeric, L.Element == R.WrappedElement {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> L.Element? in
        guard let y = y else { return nil }
        return x * y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func / <L, R>(lhs: L, rhs: R) -> Column<R.Element>
    where L: OptionalColumnProtocol, R: ColumnProtocol, L.WrappedElement: BinaryInteger, L.WrappedElement == R.Element {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> R.Element? in
        guard let x = x else { return nil }
        return x / y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func / <L, R>(lhs: L, rhs: R) -> Column<L.Element>
    where L: ColumnProtocol, R: OptionalColumnProtocol, L.Element: BinaryInteger, L.Element == R.WrappedElement {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> L.Element? in
        guard let y = y else { return nil }
        return x / y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func / <L, R>(lhs: L, rhs: R) -> Column<R.Element>
    where L: OptionalColumnProtocol, R: ColumnProtocol, L.WrappedElement: FloatingPoint, L.WrappedElement == R.Element {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> R.Element? in
        guard let x = x else { return nil }
        return x / y
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public func / <L, R>(lhs: L, rhs: R) -> Column<L.Element>
    where L: ColumnProtocol, R: OptionalColumnProtocol, L.Element: FloatingPoint, L.Element == R.WrappedElement {
    _tdZip(lhs, rhs, name: lhs.name) { (x: L.Element, y: R.Element) -> L.Element? in
        guard let y = y else { return nil }
        return x / y
    }
}

// MARK: - ColumnProtocol (elementos sem Optional, como FilledColumn)

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: AdditiveArithmetic {
    public static func + (lhs: Self, rhs: Self) -> Column<Self.Element> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> Element? in x + y }
    }

    public static func - (lhs: Self, rhs: Self) -> Column<Self.Element> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> Element? in x - y }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: Numeric {
    public static func * (lhs: Self, rhs: Self) -> Column<Self.Element> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> Element? in x * y }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: BinaryInteger {
    public static func / (lhs: Self, rhs: Self) -> Column<Self.Element> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> Element? in x / y }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: FloatingPoint {
    public static func / (lhs: Self, rhs: Self) -> Column<Self.Element> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> Element? in x / y }
    }
}

extension ColumnProtocol {
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func + (lhs: Self, rhs: Self.Element) -> Column<Self.Element> where Self.Element: AdditiveArithmetic {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> Element? in x + rhs }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func + (lhs: Self.Element, rhs: Self) -> Column<Self.Element> where Self.Element: AdditiveArithmetic {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> Element? in lhs + x }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func - (lhs: Self, rhs: Self.Element) -> Column<Self.Element> where Self.Element: AdditiveArithmetic {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> Element? in x - rhs }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func - (lhs: Self.Element, rhs: Self) -> Column<Self.Element> where Self.Element: AdditiveArithmetic {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> Element? in lhs - x }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: Numeric {
    public static func * (lhs: Self, rhs: Self.Element) -> Column<Self.Element> {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> Element? in x * rhs }
    }

    public static func * (lhs: Self.Element, rhs: Self) -> Column<Self.Element> {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> Element? in lhs * x }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: BinaryInteger {
    public static func / (lhs: Self, rhs: Self.Element) -> Column<Self.Element> {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> Element? in x / rhs }
    }

    public static func / (lhs: Self.Element, rhs: Self) -> Column<Self.Element> {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> Element? in lhs / x }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: FloatingPoint {
    public static func / (lhs: Self, rhs: Self.Element) -> Column<Self.Element> {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> Element? in x / rhs }
    }

    public static func / (lhs: Self.Element, rhs: Self) -> Column<Self.Element> {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> Element? in lhs / x }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnProtocol where Self.Element: Comparable {
    public static func < (lhs: Self, rhs: Self.Element) -> [Bool] { _tdCompare(lhs) { $0 < rhs } }
    public static func < (lhs: Self.Element, rhs: Self) -> [Bool] { _tdCompare(rhs) { lhs < $0 } }
    public static func <= (lhs: Self, rhs: Self.Element) -> [Bool] { _tdCompare(lhs) { $0 <= rhs } }
    public static func <= (lhs: Self.Element, rhs: Self) -> [Bool] { _tdCompare(rhs) { lhs <= $0 } }
    public static func > (lhs: Self, rhs: Self.Element) -> [Bool] { _tdCompare(lhs) { $0 > rhs } }
    public static func > (lhs: Self.Element, rhs: Self) -> [Bool] { _tdCompare(rhs) { lhs > $0 } }
    public static func >= (lhs: Self, rhs: Self.Element) -> [Bool] { _tdCompare(lhs) { $0 >= rhs } }
    public static func >= (lhs: Self.Element, rhs: Self) -> [Bool] { _tdCompare(rhs) { lhs >= $0 } }
    public static func == (lhs: Self, rhs: Self.Element) -> [Bool] { _tdCompare(lhs) { $0 == rhs } }
    public static func == (lhs: Self.Element, rhs: Self) -> [Bool] { _tdCompare(rhs) { lhs == $0 } }
    public static func != (lhs: Self, rhs: Self.Element) -> [Bool] { _tdCompare(lhs) { $0 != rhs } }
    public static func != (lhs: Self.Element, rhs: Self) -> [Bool] { _tdCompare(rhs) { lhs != $0 } }
}

// MARK: - OptionalColumnProtocol (nil de qualquer lado dá nil)

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: AdditiveArithmetic {
    public static func + (lhs: Self, rhs: Self) -> Column<Self.WrappedElement> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> WrappedElement? in
            guard let a = x, let b = y else { return nil }
            return a + b
        }
    }

    public static func - (lhs: Self, rhs: Self) -> Column<Self.WrappedElement> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> WrappedElement? in
            guard let a = x, let b = y else { return nil }
            return a - b
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: Numeric {
    public static func * (lhs: Self, rhs: Self) -> Column<Self.WrappedElement> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> WrappedElement? in
            guard let a = x, let b = y else { return nil }
            return a * b
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: BinaryInteger {
    public static func / (lhs: Self, rhs: Self) -> Column<Self.WrappedElement> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> WrappedElement? in
            guard let a = x, let b = y else { return nil }
            return a / b
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: FloatingPoint {
    public static func / (lhs: Self, rhs: Self) -> Column<Self.WrappedElement> {
        _tdZip(lhs, rhs, name: lhs.name) { (x: Element, y: Element) -> WrappedElement? in
            guard let a = x, let b = y else { return nil }
            return a / b
        }
    }
}

extension OptionalColumnProtocol {
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func + (lhs: Self, rhs: Self.WrappedElement) -> Column<Self.WrappedElement> where Self.WrappedElement: AdditiveArithmetic {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> WrappedElement? in x.map { $0 + rhs } }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func + (lhs: Self.WrappedElement, rhs: Self) -> Column<Self.WrappedElement> where Self.WrappedElement: AdditiveArithmetic {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> WrappedElement? in x.map { lhs + $0 } }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func - (lhs: Self, rhs: Self.WrappedElement) -> Column<Self.WrappedElement> where Self.WrappedElement: AdditiveArithmetic {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> WrappedElement? in x.map { $0 - rhs } }
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public static func - (lhs: Self.WrappedElement, rhs: Self) -> Column<Self.WrappedElement> where Self.WrappedElement: AdditiveArithmetic {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> WrappedElement? in x.map { lhs - $0 } }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: Numeric {
    public static func * (lhs: Self, rhs: Self.WrappedElement) -> Column<Self.WrappedElement> {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> WrappedElement? in x.map { $0 * rhs } }
    }

    public static func * (lhs: Self.WrappedElement, rhs: Self) -> Column<Self.WrappedElement> {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> WrappedElement? in x.map { lhs * $0 } }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: BinaryInteger {
    public static func / (lhs: Self, rhs: Self.WrappedElement) -> Column<Self.WrappedElement> {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> WrappedElement? in x.map { $0 / rhs } }
    }

    public static func / (lhs: Self.WrappedElement, rhs: Self) -> Column<Self.WrappedElement> {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> WrappedElement? in x.map { lhs / $0 } }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol where Self.WrappedElement: FloatingPoint {
    public static func / (lhs: Self, rhs: Self.WrappedElement) -> Column<Self.WrappedElement> {
        _tdMap(lhs, name: lhs.name) { (x: Element) -> WrappedElement? in x.map { $0 / rhs } }
    }

    public static func / (lhs: Self.WrappedElement, rhs: Self) -> Column<Self.WrappedElement> {
        _tdMap(rhs, name: rhs.name) { (x: Element) -> WrappedElement? in x.map { lhs / $0 } }
    }
}

// MARK: - atribuições compostas

/// aplica f a cada elemento presente de uma coluna mutável de Optional (no lugar)
internal func _tdUpdate<C: MutableCollection, W>(_ c: inout C, _ f: (W) -> W) where C.Element == W? {
    var i = c.startIndex
    while i != c.endIndex {
        if let v = c[i] { c[i] = f(v) }
        i = c.index(after: i)
    }
}

/// aplica f aos pares (elemento, valor da coleção); nil de qualquer lado dá nil
internal func _tdUpdatePairs<C: MutableCollection, D: Collection, W>(_ c: inout C, _ d: D, _ f: (W, W) -> W)
    where C.Element == W?, D.Element == W {
    precondition(c.count == d.count, "TabularData: a coleção tem tamanho diferente da coluna")
    var i = c.startIndex
    var j = d.startIndex
    while i != c.endIndex {
        if let v = c[i] { c[i] = f(v, d[j]) }
        i = c.index(after: i)
        j = d.index(after: j)
    }
}

internal func _tdUpdatePairsOpt<C: MutableCollection, D: Collection, W>(_ c: inout C, _ d: D, _ f: (W, W) -> W)
    where C.Element == W?, D.Element == W? {
    precondition(c.count == d.count, "TabularData: a coleção tem tamanho diferente da coluna")
    var i = c.startIndex
    var j = d.startIndex
    while i != c.endIndex {
        if let v = c[i], let w = d[j] { c[i] = f(v, w) } else { c[i] = nil }
        i = c.index(after: i)
        j = d.index(after: j)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column {
    public static func += (lhs: inout Column<WrappedElement>, rhs: WrappedElement) where WrappedElement: AdditiveArithmetic {
        _tdUpdate(&lhs) { $0 + rhs }
    }
    public static func -= (lhs: inout Column<WrappedElement>, rhs: WrappedElement) where WrappedElement: AdditiveArithmetic {
        _tdUpdate(&lhs) { $0 - rhs }
    }
    public static func *= (lhs: inout Column<WrappedElement>, rhs: WrappedElement) where WrappedElement: Numeric {
        _tdUpdate(&lhs) { $0 * rhs }
    }
    public static func /= (lhs: inout Column<WrappedElement>, rhs: WrappedElement) where WrappedElement: BinaryInteger {
        _tdUpdate(&lhs) { $0 / rhs }
    }
    public static func /= (lhs: inout Column<WrappedElement>, rhs: WrappedElement) where WrappedElement: FloatingPoint {
        _tdUpdate(&lhs) { $0 / rhs }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice {
    public static func += (lhs: inout ColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: AdditiveArithmetic {
        _tdUpdate(&lhs) { $0 + rhs }
    }
    public static func -= (lhs: inout ColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: AdditiveArithmetic {
        _tdUpdate(&lhs) { $0 - rhs }
    }
    public static func *= (lhs: inout ColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: Numeric {
        _tdUpdate(&lhs) { $0 * rhs }
    }
    public static func /= (lhs: inout ColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: BinaryInteger {
        _tdUpdate(&lhs) { $0 / rhs }
    }
    public static func /= (lhs: inout ColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: FloatingPoint {
        _tdUpdate(&lhs) { $0 / rhs }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice {
    public static func += (lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: AdditiveArithmetic {
        _tdUpdate(&lhs) { $0 + rhs }
    }
    public static func -= (lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: AdditiveArithmetic {
        _tdUpdate(&lhs) { $0 - rhs }
    }
    public static func *= (lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: Numeric {
        _tdUpdate(&lhs) { $0 * rhs }
    }
    public static func /= (lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: BinaryInteger {
        _tdUpdate(&lhs) { $0 / rhs }
    }
    public static func /= (lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: WrappedElement) where WrappedElement: FloatingPoint {
        _tdUpdate(&lhs) { $0 / rhs }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column {
    public static func += <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 + $1 }
    }
    public static func += <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 + $1 }
    }
    public static func -= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 - $1 }
    }
    public static func -= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 - $1 }
    }
    public static func *= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: Numeric, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 * $1 }
    }
    public static func *= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: Numeric, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 * $1 }
    }
    public static func /= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: BinaryInteger, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: BinaryInteger, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: FloatingPoint, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout Column<WrappedElement>, rhs: C) where WrappedElement: FloatingPoint, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 / $1 }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice {
    public static func += <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 + $1 }
    }
    public static func += <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 + $1 }
    }
    public static func -= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 - $1 }
    }
    public static func -= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 - $1 }
    }
    public static func *= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: Numeric, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 * $1 }
    }
    public static func *= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: Numeric, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 * $1 }
    }
    public static func /= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: BinaryInteger, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: BinaryInteger, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: FloatingPoint, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout ColumnSlice<WrappedElement>, rhs: C) where WrappedElement: FloatingPoint, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 / $1 }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice {
    public static func += <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 + $1 }
    }
    public static func += <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 + $1 }
    }
    public static func -= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 - $1 }
    }
    public static func -= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: AdditiveArithmetic, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 - $1 }
    }
    public static func *= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: Numeric, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 * $1 }
    }
    public static func *= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: Numeric, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 * $1 }
    }
    public static func /= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: BinaryInteger, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: BinaryInteger, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: FloatingPoint, WrappedElement == C.Element, C: Collection {
        _tdUpdatePairs(&lhs, rhs) { $0 / $1 }
    }
    public static func /= <C>(lhs: inout DiscontiguousColumnSlice<WrappedElement>, rhs: C) where WrappedElement: FloatingPoint, C: Collection, C.Element == WrappedElement? {
        _tdUpdatePairsOpt(&lhs, rhs) { $0 / $1 }
    }
}

// MARK: - estatísticas

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: Comparable {
    public func min() -> Column<WrappedElement>.Element { argmin().flatMap { self[$0] } }
    public func max() -> Column<WrappedElement>.Element { argmax().flatMap { self[$0] } }
    public func argmin() -> Int? { _tdArgExtreme(self) { $0 < $1 } }
    public func argmax() -> Int? { _tdArgExtreme(self) { $0 > $1 } }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: Comparable {
    public func min() -> DiscontiguousColumnSlice<WrappedElement>.Element { argmin().flatMap { self[$0] } }
    public func max() -> DiscontiguousColumnSlice<WrappedElement>.Element { argmax().flatMap { self[$0] } }
    public func argmin() -> Int? { _tdArgExtreme(self) { $0 < $1 } }
    public func argmax() -> Int? { _tdArgExtreme(self) { $0 > $1 } }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: Comparable {
    public func min() -> ColumnSlice<WrappedElement>.Element { argmin().flatMap { self[$0] } }
    public func max() -> ColumnSlice<WrappedElement>.Element { argmax().flatMap { self[$0] } }
    public func argmin() -> Int? { _tdArgExtreme(self) { $0 < $1 } }
    public func argmax() -> Int? { _tdArgExtreme(self) { $0 > $1 } }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: AdditiveArithmetic {
    public func sum() -> WrappedElement { _tdSum(self) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: AdditiveArithmetic {
    public func sum() -> WrappedElement { _tdSum(self) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: AdditiveArithmetic {
    public func sum() -> WrappedElement { _tdSum(self) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: FloatingPoint {
    public func mean() -> Column<WrappedElement>.Element {
        _tdMeanStdF(_tdPresent(self) as [WrappedElement], ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> Column<WrappedElement>.Element {
        _tdMeanStdF(_tdPresent(self) as [WrappedElement], ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: FloatingPoint {
    public func mean() -> DiscontiguousColumnSlice<WrappedElement>.Element {
        _tdMeanStdF(_tdPresent(self) as [WrappedElement], ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> DiscontiguousColumnSlice<WrappedElement>.Element {
        _tdMeanStdF(_tdPresent(self) as [WrappedElement], ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: FloatingPoint {
    public func mean() -> ColumnSlice<WrappedElement>.Element {
        _tdMeanStdF(_tdPresent(self) as [WrappedElement], ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> ColumnSlice<WrappedElement>.Element {
        _tdMeanStdF(_tdPresent(self) as [WrappedElement], ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: BinaryInteger {
    public func mean() -> Double? {
        _tdMeanStd(_tdPresent(_tdIntDoubles(self)), ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> Double? {
        _tdMeanStd(_tdPresent(_tdIntDoubles(self)), ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: BinaryInteger {
    public func mean() -> Double? {
        _tdMeanStd(_tdPresent(_tdIntDoubles(self)), ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> Double? {
        _tdMeanStd(_tdPresent(_tdIntDoubles(self)), ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: BinaryInteger {
    public func mean() -> Double? {
        _tdMeanStd(_tdPresent(_tdIntDoubles(self)), ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> Double? {
        _tdMeanStd(_tdPresent(_tdIntDoubles(self)), ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: BinaryFloatingPoint {
    public func numericSummary() -> NumericSummary<WrappedElement> { _tdNumericSummary(_tdFloats(self)) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: BinaryFloatingPoint {
    public func numericSummary() -> NumericSummary<WrappedElement> { _tdNumericSummary(_tdFloats(self)) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: BinaryFloatingPoint {
    public func numericSummary() -> NumericSummary<WrappedElement> { _tdNumericSummary(_tdFloats(self)) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: BinaryInteger {
    public func numericSummary() -> NumericSummary<Double> { _tdNumericSummary(_tdIntDoubles(self)) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: BinaryInteger {
    public func numericSummary() -> NumericSummary<Double> { _tdNumericSummary(_tdIntDoubles(self)) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: BinaryInteger {
    public func numericSummary() -> NumericSummary<Double> { _tdNumericSummary(_tdIntDoubles(self)) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column where WrappedElement: Hashable {
    public func summary() -> CategoricalSummary<WrappedElement> { _tdCategoricalSummary(self) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice where WrappedElement: Hashable {
    public func summary() -> CategoricalSummary<WrappedElement> { _tdCategoricalSummary(self) }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice where WrappedElement: Hashable {
    public func summary() -> CategoricalSummary<WrappedElement> { _tdCategoricalSummary(self) }
}

// MARK: - FilledColumn

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn where Base.WrappedElement: Hashable {
    public func summary() -> CategoricalSummary<FilledColumn<Base>.WrappedElement> {
        _tdCategoricalSummary(_values.map { Optional($0) })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn where Base.WrappedElement: Comparable {
    public func min() -> FilledColumn<Base>.Element? { argmin().map { self[$0] } }
    public func max() -> FilledColumn<Base>.Element? { argmax().map { self[$0] } }
    public func argmin() -> Base.Index? { _tdArgExtremeFilled(self) { $0 < $1 } }
    public func argmax() -> FilledColumn<Base>.Index? { _tdArgExtremeFilled(self) { $0 > $1 } }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn where Base.WrappedElement: BinaryInteger {
    public func sum() -> FilledColumn<Base>.Element {
        var acc = Base.WrappedElement.zero
        for v in _values { acc += v }
        return acc
    }
    public func mean() -> Double? {
        _tdMeanStd(_values.map { Double($0) }, ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> Double? {
        _tdMeanStd(_values.map { Double($0) }, ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn where Base.WrappedElement: FloatingPoint {
    public func sum() -> FilledColumn<Base>.Element {
        var acc = Base.WrappedElement.zero
        for v in _values { acc += v }
        return acc
    }
    public func mean() -> FilledColumn<Base>.Element? {
        _tdMeanStdF(_values, ddof: 0).mean
    }
    public func standardDeviation(deltaDegreesOfFreedom: Int = 1) -> FilledColumn<Base>.Element? {
        _tdMeanStdF(_values, ddof: deltaDegreesOfFreedom).std
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn where Base.WrappedElement: BinaryFloatingPoint {
    public func numericSummary() -> NumericSummary<Base.WrappedElement> {
        _tdNumericSummary(_values.map { Optional($0) })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn where Base.WrappedElement: BinaryInteger {
    public func numericSummary() -> NumericSummary<Double> {
        _tdNumericSummary(_values.map { Optional(Double($0)) })
    }
}
