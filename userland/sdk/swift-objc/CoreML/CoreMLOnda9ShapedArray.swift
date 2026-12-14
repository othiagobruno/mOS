// mOS — CoreML (onda 9): MLShapedArray, MLShapedArraySlice, MLShapedArrayProtocol e a ponte com o MLMultiArray e o
// MLFeatureValue. Assinaturas do CoreML.swiftinterface do SDK; implementação própria, na CPU.
//
// O armazenamento é um buffer de Scalar com contagem de referências (_MLShapedArrayStorage) mais deslocamento, forma
// e passos (em elementos), como uma vista. MLShapedArray e MLShapedArraySlice são vistas sobre ele; a mutação copia
// antes (copy-on-write) quando o buffer é compartilhado. bytesNoCopy guarda o ponteiro do chamador num Data sem
// cópia, que chama o deallocator quando a última vista some. As conversões de tipo passam por Double (os tipos
// escalares do CoreML cabem nele sem perda: Double, Float, Int32, Int8). O Float16 do Swift não existe no macOS
// x86_64 e o SDK marca a conformidade do Float16 como indisponível no macOS: fica de fora; o MLMultiArray Float16 é
// lido e gravado pela conversão de meia precisão abaixo.

@_exported import CoreML
import Foundation

// ---------------------------------------------------------------- escalares

public protocol MLShapedArrayScalar {
    static var multiArrayDataType: MLMultiArrayDataType { get }
}

extension Int32: MLShapedArrayScalar {
    public static var multiArrayDataType: MLMultiArrayDataType { .int32 }
}

extension Int8: MLShapedArrayScalar {
    public static var multiArrayDataType: MLMultiArrayDataType { .int8 }
}

extension Double: MLShapedArrayScalar {
    public static var multiArrayDataType: MLMultiArrayDataType { .double }
}

extension Float: MLShapedArrayScalar {
    public static var multiArrayDataType: MLMultiArrayDataType { .float32 }
}

// Conversões entre os escalares e Double (o meio comum de todas as conversões de tipo).
@inline(__always)
internal func _mlScalarToDouble<S>(_ v: S) -> Double {
    switch v {
    case let x as Double: return x
    case let x as Float: return Double(x)
    case let x as Int32: return Double(x)
    case let x as Int8: return Double(x)
    case let x as Int16: return Double(x)
    case let x as UInt8: return Double(x)
    case let x as UInt16: return Double(x)
    case let x as UInt32: return Double(x)
    case let x as Int: return Double(x)
    case let x as Bool: return x ? 1 : 0
    default: preconditionFailure("tipo escalar sem conversão numérica: \(S.self)")
    }
}

@inline(__always)
internal func _mlClampInt(_ d: Double, _ lo: Double, _ hi: Double) -> Double {
    if d.isNaN { return 0 }
    return Swift.min(Swift.max(d.rounded(.towardZero), lo), hi)
}

@inline(__always)
internal func _mlScalarFromDouble<S>(_ d: Double, as _: S.Type) -> S {
    if S.self == Double.self { return d as! S }
    if S.self == Float.self { return Float(d) as! S }
    if S.self == Int32.self { return Int32(_mlClampInt(d, -2147483648, 2147483647)) as! S }
    if S.self == Int8.self { return Int8(_mlClampInt(d, -128, 127)) as! S }
    if S.self == Int16.self { return Int16(_mlClampInt(d, -32768, 32767)) as! S }
    if S.self == UInt8.self { return UInt8(_mlClampInt(d, 0, 255)) as! S }
    if S.self == UInt16.self { return UInt16(_mlClampInt(d, 0, 65535)) as! S }
    if S.self == UInt32.self { return UInt32(_mlClampInt(d, 0, 4294967295)) as! S }
    if S.self == Int.self { return Int(_mlClampInt(d, -9.2233720368547758e18, 9.2233720368547748e18)) as! S }
    if S.self == Bool.self { return (d != 0) as! S }
    preconditionFailure("tipo escalar sem conversão numérica: \(S.self)")
}

// Meia precisão IEEE 754 (o Float16 do Swift não existe no macOS x86_64).
internal func _mlHalfToFloat(_ h: UInt16) -> Float {
    let s = UInt32(h >> 15) << 31
    var e = UInt32((h >> 10) & 0x1f)
    var m = UInt32(h & 0x3ff)
    let bits: UInt32
    if e == 0 {
        if m == 0 {
            bits = s
        } else {
            e = 127 - 15 + 1
            while m & 0x400 == 0 { m <<= 1; e -= 1 }
            m &= 0x3ff
            bits = s | (e << 23) | (m << 13)
        }
    } else if e == 31 {
        bits = s | 0x7f80_0000 | (m << 13)
    } else {
        bits = s | ((e - 15 + 127) << 23) | (m << 13)
    }
    return Float(bitPattern: bits)
}

internal func _mlFloatToHalf(_ x: Float) -> UInt16 {
    let u = x.bitPattern
    let s = (u >> 16) & 0x8000
    let ex = Int32((u >> 23) & 0xff)
    var m = u & 0x7f_ffff
    if ex == 0xff { return UInt16(s | 0x7c00 | (m != 0 ? 0x200 : 0)) }
    let e = ex - 127 + 15
    if e >= 31 { return UInt16(s | 0x7c00) }
    if e <= 0 {
        if e < -10 { return UInt16(s) }
        m |= 0x80_0000
        let sh = UInt32(14 - e)
        var r = m >> sh
        let rem = m & ((1 << sh) - 1), half = UInt32(1) << (sh - 1)
        if rem > half || (rem == half && r & 1 == 1) { r += 1 }
        return UInt16(s | r)
    }
    var r = (UInt32(e) << 10) | (m >> 13)
    let rem = m & 0x1fff
    if rem > 0x1000 || (rem == 0x1000 && r & 1 == 1) { r += 1 }
    return UInt16(s | r)
}

// Leitura e escrita de um elemento de MLMultiArray pelo tipo de dado.
internal func _mlElementSize(_ t: MLMultiArrayDataType) -> Int {
    switch t {
    case .double: return 8
    case .float32, .int32: return 4
    case .float16: return 2
    case .int8: return 1
    @unknown default: return 0
    }
}

internal func _mlLoad(_ p: UnsafeRawPointer, _ t: MLMultiArrayDataType) -> Double {
    switch t {
    case .double: return p.loadUnaligned(as: Double.self)
    case .float32: return Double(p.loadUnaligned(as: Float.self))
    case .float16: return Double(_mlHalfToFloat(p.loadUnaligned(as: UInt16.self)))
    case .int32: return Double(p.loadUnaligned(as: Int32.self))
    case .int8: return Double(p.loadUnaligned(as: Int8.self))
    @unknown default: return 0
    }
}

internal func _mlStore(_ p: UnsafeMutableRawPointer, _ t: MLMultiArrayDataType, _ v: Double) {
    switch t {
    case .double: p.storeBytes(of: v, as: Double.self)
    case .float32: p.storeBytes(of: Float(v), as: Float.self)
    case .float16: p.storeBytes(of: _mlFloatToHalf(Float(v)), as: UInt16.self)
    case .int32: p.storeBytes(of: Int32(_mlClampInt(v, -2147483648, 2147483647)), as: Int32.self)
    case .int8: p.storeBytes(of: Int8(_mlClampInt(v, -128, 127)), as: Int8.self)
    @unknown default: break
    }
}

// ---------------------------------------------------------------- formas e passos

// O Foundation do mOS importa NSArray<NSNumber *> como NSArray (sem a ponte para [NSNumber]).
@inline(__always) internal func _mlInts(_ a: NSArray) -> [Int] {
    var r = [Int]()
    r.reserveCapacity(a.count)
    for i in 0..<a.count { r.append((a.object(at: i) as! NSNumber).intValue) }
    return r
}

@inline(__always) internal func _mlNSArray(_ items: [AnyObject]) -> NSArray {
    items.withUnsafeBufferPointer { b in
        NSArray(objects: UnsafePointer<AnyObject>(b.baseAddress ?? UnsafePointer(bitPattern: 8)!), count: b.count)
    }
}

@inline(__always) internal func _mlNumbers(_ v: [Int]) -> NSArray { _mlNSArray(v.map { NSNumber(value: $0) }) }

internal func _mlContiguousStrides(_ shape: [Int]) -> [Int] {
    var st = [Int](repeating: 1, count: shape.count)
    var acc = 1
    for a in stride(from: shape.count - 1, through: 0, by: -1) {
        st[a] = acc
        acc *= Swift.max(shape[a], 1)
    }
    return st
}

internal func _mlFirstMajorStrides(_ shape: [Int]) -> [Int] {
    var st = [Int](repeating: 1, count: shape.count)
    var acc = 1
    for a in 0..<shape.count {
        st[a] = acc
        acc *= Swift.max(shape[a], 1)
    }
    return st
}

internal func _mlScalarCount(_ shape: [Int]) -> Int { shape.reduce(1, *) }

// Elementos que a vista alcança a partir do deslocamento (o maior índice + 1).
internal func _mlExtent(_ shape: [Int], _ strides: [Int]) -> Int {
    if shape.contains(0) { return 0 }
    var mx = 0
    for a in 0..<shape.count { mx += (shape[a] - 1) * strides[a] }
    return mx + 1
}

// Percorre os deslocamentos de uma vista na ordem lógica (último eixo mais rápido).
internal func _mlForEachOffset(_ shape: [Int], _ strides: [Int], _ body: (Int) -> Void) {
    let n = _mlScalarCount(shape)
    if n == 0 { return }
    let r = shape.count
    if r == 0 { body(0); return }
    var idx = [Int](repeating: 0, count: r)
    var off = 0
    for _ in 0..<n {
        body(off)
        var a = r - 1
        while a >= 0 {
            idx[a] += 1
            off += strides[a]
            if idx[a] < shape[a] { break }
            off -= strides[a] * idx[a]
            idx[a] = 0
            a -= 1
        }
    }
}

// ---------------------------------------------------------------- armazenamento

internal final class _MLShapedArrayStorage<Scalar>: @unchecked Sendable {
    internal let base: UnsafeMutablePointer<Scalar>
    internal let capacity: Int
    // memória do chamador (bytesNoCopy): o Data sem cópia chama o deallocator quando este objeto morre
    internal let keeper: Data?

    internal init(capacity: Int) {
        self.capacity = capacity
        base = UnsafeMutablePointer<Scalar>.allocate(capacity: Swift.max(capacity, 1))
        keeper = nil
    }

    internal init(foreign p: UnsafeMutablePointer<Scalar>, capacity: Int, keeper: Data) {
        self.base = p
        self.capacity = capacity
        self.keeper = keeper
    }

    deinit {
        if keeper == nil { base.deallocate() }
    }
}

// A vista: buffer + deslocamento + forma + passos. Usada pelas duas estruturas públicas.
internal struct _MLShapedView<Scalar> {
    internal var storage: _MLShapedArrayStorage<Scalar>
    internal var offset: Int
    internal var shape: [Int]
    internal var strides: [Int]

    internal init(storage: _MLShapedArrayStorage<Scalar>, offset: Int, shape: [Int], strides: [Int]) {
        self.storage = storage
        self.offset = offset
        self.shape = shape
        self.strides = strides
    }

    internal init(scalars: [Scalar], shape: [Int]) {
        precondition(shape.allSatisfy { $0 >= 0 }, "MLShapedArray: forma com dimensão negativa")
        precondition(scalars.count == _mlScalarCount(shape), "MLShapedArray: \(scalars.count) escalares para a forma \(shape)")
        let st = _MLShapedArrayStorage<Scalar>(capacity: scalars.count)
        scalars.withUnsafeBufferPointer { b in
            if let p = b.baseAddress { st.base.initialize(from: p, count: b.count) }
        }
        self.init(storage: st, offset: 0, shape: shape, strides: _mlContiguousStrides(shape))
    }

    internal var count: Int { _mlScalarCount(shape) }

    internal var scalars: [Scalar] {
        var out = [Scalar]()
        out.reserveCapacity(count)
        let p = storage.base + offset
        _mlForEachOffset(shape, strides) { out.append(p[$0]) }
        return out
    }

    internal var isContiguous: Bool { strides == _mlContiguousStrides(shape) || count <= 1 }

    internal mutating func makeUnique() {
        if !isKnownUniquelyReferenced(&storage) {
            self = _MLShapedView(scalars: scalars, shape: shape)
        }
    }

    internal func offset(of indices: [Int]) -> Int {
        precondition(indices.count == shape.count, "MLShapedArray: \(indices.count) índices para posto \(shape.count)")
        var off = offset
        for a in 0..<indices.count {
            precondition(indices[a] >= 0 && indices[a] < shape[a], "MLShapedArray: índice \(indices[a]) fora de 0..<\(shape[a])")
            off += indices[a] * strides[a]
        }
        return off
    }

    // vista que fixa os primeiros eixos (indices.count <= posto)
    internal func leading(_ indices: [Int]) -> _MLShapedView {
        precondition(indices.count <= shape.count, "MLShapedArray: \(indices.count) índices para posto \(shape.count)")
        var off = offset
        for a in 0..<indices.count {
            precondition(indices[a] >= 0 && indices[a] < shape[a], "MLShapedArray: índice \(indices[a]) fora de 0..<\(shape[a])")
            off += indices[a] * strides[a]
        }
        return _MLShapedView(storage: storage, offset: off, shape: Array(shape.dropFirst(indices.count)),
                             strides: Array(strides.dropFirst(indices.count)))
    }

    // vista que recorta os primeiros eixos (ranges.count <= posto)
    internal func ranged(_ ranges: [Range<Int>]) -> _MLShapedView {
        precondition(ranges.count <= shape.count, "MLShapedArray: \(ranges.count) intervalos para posto \(shape.count)")
        var off = offset
        var sh = shape
        for a in 0..<ranges.count {
            let r = ranges[a]
            precondition(r.lowerBound >= 0 && r.upperBound <= shape[a], "MLShapedArray: intervalo \(r) fora de 0..<\(shape[a])")
            off += r.lowerBound * strides[a]
            sh[a] = r.count
        }
        return _MLShapedView(storage: storage, offset: off, shape: sh, strides: strides)
    }

    // grava os escalares de outra vista (mesma forma) na região desta
    internal mutating func assign(_ other: _MLShapedView, at region: (_MLShapedView) -> _MLShapedView) {
        let src = other.scalars
        makeUnique()
        let dst = region(self)
        precondition(dst.shape == other.shape, "MLShapedArray: forma \(other.shape) gravada numa região \(dst.shape)")
        let p = storage.base + dst.offset
        var i = 0
        _mlForEachOffset(dst.shape, dst.strides) { p[$0] = src[i]; i += 1 }
    }

    internal mutating func setScalars<C: Collection>(_ c: C) where C.Element == Scalar {
        precondition(c.count == count, "MLShapedArray: \(c.count) escalares para \(count) posições")
        makeUnique()
        let p = storage.base + offset
        var it = c.makeIterator()
        _mlForEachOffset(shape, strides) { p[$0] = it.next()! }
    }

    internal func withBuffer<R>(_ body: (UnsafeBufferPointer<Scalar>, [Int], [Int]) throws -> R) rethrows -> R {
        try body(UnsafeBufferPointer(start: storage.base + offset, count: _mlExtent(shape, strides)), shape, strides)
    }

    internal mutating func withMutableBuffer<R>(_ body: (inout UnsafeMutableBufferPointer<Scalar>, [Int], [Int]) throws -> R) rethrows -> R {
        makeUnique()
        var b = UnsafeMutableBufferPointer(start: storage.base + offset, count: _mlExtent(shape, strides))
        return try body(&b, shape, strides)
    }

    // novo buffer com o layout pedido
    internal func relayout(_ layout: MLShapedArrayBufferLayout) -> _MLShapedView {
        let st: [Int]
        switch layout {
        case .lastMajorContiguous: st = _mlContiguousStrides(shape)
        case .firstMajorContiguous: st = _mlFirstMajorStrides(shape)
        case .strides(let s):
            precondition(s.count == shape.count, "MLShapedArray: \(s.count) passos para posto \(shape.count)")
            st = s
        }
        let ext = _mlExtent(shape, st)
        let box = _MLShapedArrayStorage<Scalar>(capacity: ext)
        let src = scalars
        if let first = src.first { box.base.initialize(repeating: first, count: ext) }
        var i = 0
        _mlForEachOffset(shape, st) { box.base[$0] = src[i]; i += 1 }
        return _MLShapedView(storage: box, offset: 0, shape: shape, strides: st)
    }

    internal static func uninitialized(shape: [Int], _ initializer: (inout UnsafeMutableBufferPointer<Scalar>, [Int]) throws -> Void) rethrows -> _MLShapedView {
        precondition(shape.allSatisfy { $0 >= 0 }, "MLShapedArray: forma com dimensão negativa")
        let n = _mlScalarCount(shape)
        let st = _MLShapedArrayStorage<Scalar>(capacity: n)
        var b = UnsafeMutableBufferPointer(start: st.base, count: n)
        try initializer(&b, _mlContiguousStrides(shape))
        return _MLShapedView(storage: st, offset: 0, shape: shape, strides: _mlContiguousStrides(shape))
    }

    internal static func noCopy(bytes: UnsafeRawPointer, shape: [Int], strides: [Int], deallocator: Data.Deallocator) -> _MLShapedView {
        precondition(shape.count == strides.count, "MLShapedArray: \(strides.count) passos para posto \(shape.count)")
        let ext = _mlExtent(shape, strides)
        let raw = UnsafeMutableRawPointer(mutating: bytes)
        let keeper = Data(bytesNoCopy: raw, count: Swift.max(ext * MemoryLayout<Scalar>.stride, 1), deallocator: deallocator)
        let p = raw.assumingMemoryBound(to: Scalar.self)
        return _MLShapedView(storage: _MLShapedArrayStorage(foreign: p, capacity: ext, keeper: keeper),
                             offset: 0, shape: shape, strides: strides)
    }

    internal static func fromData(_ data: Data, shape: [Int], strides: [Int]) -> _MLShapedView {
        precondition(shape.count == strides.count, "MLShapedArray: \(strides.count) passos para posto \(shape.count)")
        let ext = _mlExtent(shape, strides)
        precondition(data.count >= ext * MemoryLayout<Scalar>.stride, "MLShapedArray: o Data tem \(data.count) bytes, menos que a forma pede")
        let box = _MLShapedArrayStorage<Scalar>(capacity: ext)
        data.withUnsafeBytes { raw in
            for i in 0..<ext {
                (box.base + i).initialize(to: raw.loadUnaligned(fromByteOffset: i * MemoryLayout<Scalar>.stride, as: Scalar.self))
            }
        }
        return _MLShapedView(storage: box, offset: 0, shape: shape, strides: strides)
    }

    internal static func concatenating<S: Sequence>(_ arrays: S, axis: Int) -> _MLShapedView where S.Element: MLShapedArrayProtocol, S.Element.Scalar == Scalar {
        let list = Array(arrays)
        precondition(!list.isEmpty, "MLShapedArray: concatenação sem arrays")
        let rank = list[0].shape.count
        let ax = axis < 0 ? axis + rank : axis
        precondition(ax >= 0 && ax < rank, "MLShapedArray: eixo \(axis) fora do posto \(rank)")
        var outShape = list[0].shape
        outShape[ax] = 0
        for a in list {
            precondition(a.shape.count == rank, "MLShapedArray: postos diferentes na concatenação")
            for d in 0..<rank where d != ax { precondition(a.shape[d] == list[0].shape[d], "MLShapedArray: formas incompatíveis na concatenação") }
            outShape[ax] += a.shape[ax]
        }
        // ordem lógica: blocos de (eixos antes de ax) x (fatia de cada array)
        let outer = outShape[..<ax].reduce(1, *)
        var parts: [[Scalar]] = list.map { $0.scalars }
        var out = [Scalar]()
        out.reserveCapacity(_mlScalarCount(outShape))
        for o in 0..<outer {
            for k in 0..<list.count {
                let inner = list[k].shape[ax...].reduce(1, *)
                out.append(contentsOf: parts[k][(o * inner)..<((o + 1) * inner)])
            }
        }
        parts.removeAll()
        return _MLShapedView(scalars: out, shape: outShape)
    }

    internal static func fromMultiArray(_ m: MLMultiArray, converting: Bool) -> _MLShapedView {
        let t = m.dataType
        if !converting {
            precondition(Scalar.self is MLShapedArrayScalar.Type, "MLShapedArray: tipo escalar inválido")
            precondition((Scalar.self as! MLShapedArrayScalar.Type).multiArrayDataType == t,
                         "MLShapedArray<\(Scalar.self)>: o MLMultiArray tem outro tipo de dado (\(t.rawValue))")
        }
        let shape = _mlInts(m.shape)
        let strides = _mlInts(m.strides)
        let es = _mlElementSize(t)
        var vals = [Scalar]()
        vals.reserveCapacity(_mlScalarCount(shape))
        let p = UnsafeRawPointer(m.dataPointer)
        withExtendedLifetime(m) {
            _mlForEachOffset(shape, strides) { vals.append(_mlScalarFromDouble(_mlLoad(p + $0 * es, t), as: Scalar.self)) }
        }
        return _MLShapedView(scalars: vals, shape: shape)
    }

    internal func description(typeName: String) -> String {
        let v = scalars
        func render(_ dim: Int, _ base: Int, _ span: Int) -> String {
            if dim == shape.count { return "\(v[base])" }
            let n = shape[dim]
            let sub = span / Swift.max(n, 1)
            var parts = [String]()
            for i in 0..<n { parts.append(render(dim + 1, base + i * sub, sub)) }
            return "[" + parts.joined(separator: ", ") + "]"
        }
        if shape.isEmpty { return v.isEmpty ? "\(typeName)()" : "\(v[0])" }
        return render(0, 0, v.count)
    }
}

// ---------------------------------------------------------------- protocolo

public protocol MLShapedArrayProtocol<Scalar>: ExpressibleByArrayLiteral, MutableCollection, RandomAccessCollection where Self.Index == Int {
    associatedtype Scalar: MLShapedArrayScalar
    init(bytesNoCopy bytes: UnsafeRawPointer, shape: [Int], strides: [Int], deallocator: Data.Deallocator)
    init(unsafeUninitializedShape shape: [Int], initializingWith initializer: (_ ptr: inout UnsafeMutableBufferPointer<Self.Scalar>, _ strides: [Int]) throws -> Void) rethrows
    var shape: [Int] { get }
    var strides: [Int] { get }
    subscript<C>(sliceRanges: C) -> MLShapedArraySlice<Self.Scalar> where C: Collection, C.Element == Range<Int> { get set }
    subscript<C>(indices: C) -> MLShapedArraySlice<Self.Scalar> where C: Collection, C.Element == Int { get set }
    subscript<C>(scalarAt indices: C) -> Self.Scalar where C: Collection, C.Element == Int { get set }
    func withUnsafeShapedBufferPointer<R>(_ body: (_ ptr: UnsafeBufferPointer<Self.Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R
    mutating func withUnsafeMutableShapedBufferPointer<R>(_ body: (_ ptr: inout UnsafeMutableBufferPointer<Self.Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R
}

// Leitura genérica dos escalares de qualquer conformidade (pelos ponteiros do protocolo).
extension MLShapedArrayProtocol {
    internal var _view: _MLShapedView<Scalar> {
        if let a = self as? MLShapedArray<Scalar> { return a._v }
        if let s = self as? MLShapedArraySlice<Scalar> { return s._v }
        let vals: [Scalar] = withUnsafeShapedBufferPointer { p, sh, st in
            var out = [Scalar]()
            _mlForEachOffset(sh, st) { out.append(p[$0]) }
            return out
        }
        return _MLShapedView(scalars: vals, shape: shape)
    }
}

public protocol MLShapedArrayRangeExpression {
    func relative(toShapedArrayAxis range: Range<Int>) -> Range<Int>
}

extension Range: MLShapedArrayRangeExpression where Bound == Int {
    public func relative(toShapedArrayAxis range: Range<Int>) -> Range<Int> { self }
}

extension PartialRangeFrom: MLShapedArrayRangeExpression where Bound == Int {
    public func relative(toShapedArrayAxis range: Range<Int>) -> Range<Int> { lowerBound..<range.upperBound }
}

extension PartialRangeUpTo: MLShapedArrayRangeExpression where Bound == Int {
    public func relative(toShapedArrayAxis range: Range<Int>) -> Range<Int> { range.lowerBound..<upperBound }
}

extension ClosedRange: MLShapedArrayRangeExpression where Bound == Int {
    public func relative(toShapedArrayAxis range: Range<Int>) -> Range<Int> { lowerBound..<(upperBound + 1) }
}

extension PartialRangeThrough: MLShapedArrayRangeExpression where Bound == Int {
    public func relative(toShapedArrayAxis range: Range<Int>) -> Range<Int> { range.lowerBound..<(upperBound + 1) }
}

extension MLShapedArrayProtocol {
    internal func _ranges<C: Collection>(_ exprs: C) -> [Range<Int>] where C.Element == any MLShapedArrayRangeExpression {
        let sh = shape
        precondition(exprs.count <= sh.count, "MLShapedArray: \(exprs.count) intervalos para posto \(sh.count)")
        return exprs.enumerated().map { $0.element.relative(toShapedArrayAxis: 0..<sh[$0.offset]) }
    }

    public subscript<C>(partialSliceRanges: C) -> MLShapedArraySlice<Self.Scalar> where C: Collection, C.Element == any MLShapedArrayRangeExpression {
        get { let r: [Range<Int>] = _ranges(partialSliceRanges); return self[r] }
        set { let r: [Range<Int>] = _ranges(partialSliceRanges); self[r] = newValue }
    }

    public subscript(sliceRange: Range<Int>) -> MLShapedArraySlice<Self.Scalar> {
        get { let r: [Range<Int>] = [sliceRange]; return self[r] }
        set { let r: [Range<Int>] = [sliceRange]; self[r] = newValue }
    }

    public subscript(sliceRanges: any MLShapedArrayRangeExpression...) -> MLShapedArraySlice<Self.Scalar> {
        get { let e: [any MLShapedArrayRangeExpression] = sliceRanges; return self[e] }
        set { let e: [any MLShapedArrayRangeExpression] = sliceRanges; self[e] = newValue }
    }

    public subscript(sliceRange: any MLShapedArrayRangeExpression) -> MLShapedArraySlice<Self.Scalar> {
        get { let e: [any MLShapedArrayRangeExpression] = [sliceRange]; return self[e] }
        set { let e: [any MLShapedArrayRangeExpression] = [sliceRange]; self[e] = newValue }
    }
}

extension MLShapedArrayProtocol {
    public subscript(indices: Int...) -> MLShapedArraySlice<Self.Scalar> {
        get { let ix: [Int] = indices; return self[ix] }
        set { let ix: [Int] = indices; self[ix] = newValue }
    }

    public subscript(scalarAt indices: Int...) -> Self.Scalar {
        get { self[scalarAt: indices] }
        set { self[scalarAt: indices] = newValue }
    }
}

extension MLShapedArrayProtocol {
    public subscript(_: (UnboundedRange_) -> Void) -> MLShapedArraySlice<Self.Scalar> {
        get { let r = [Range<Int>](); return self[r] }
        set { let r = [Range<Int>](); self[r] = newValue }
    }
}

extension MLShapedArrayProtocol {
    public var isScalar: Bool { shape.isEmpty }

    public var count: Int { shape.first ?? 0 }

    public var scalarCount: Int { _mlScalarCount(shape) }

    public var scalars: [Self.Scalar] {
        get { _view.scalars }
        set {
            precondition(newValue.count == scalarCount, "MLShapedArray: \(newValue.count) escalares para \(scalarCount) posições")
            withUnsafeMutableShapedBufferPointer { p, sh, st in
                var i = 0
                _mlForEachOffset(sh, st) { p[$0] = newValue[i]; i += 1 }
            }
        }
    }

    public var scalar: Self.Scalar? {
        get { shape.isEmpty ? _view.scalars.first : nil }
        set {
            guard let v = newValue else { return }
            precondition(shape.isEmpty, "MLShapedArray.scalar: o array não é escalar (forma \(shape))")
            withUnsafeMutableShapedBufferPointer { p, _, _ in p[0] = v }
        }
    }
}

extension MLShapedArrayProtocol {
    public mutating func fill(with value: Self.Scalar) {
        withUnsafeMutableShapedBufferPointer { p, sh, st in _mlForEachOffset(sh, st) { p[$0] = value } }
    }

    public mutating func fill<C>(with collection: C) where C: Collection, Self.Scalar == C.Element {
        let vals = Array(collection)
        precondition(vals.count == scalarCount, "MLShapedArray.fill: \(vals.count) escalares para \(scalarCount) posições")
        scalars = vals
    }
}

extension MLShapedArrayProtocol {
    public func index(after: Self.Index) -> Self.Index { after + 1 }

    public func index(_ index: Self.Index, offsetBy distance: Int) -> Self.Index { index + distance }

    public subscript(index: Int) -> MLShapedArraySlice<Self.Scalar> {
        get { let ix: [Int] = [index]; return self[ix] }
        set { let ix: [Int] = [index]; self[ix] = newValue }
    }
}

extension MLShapedArrayProtocol where Self.Scalar: BinaryFloatingPoint, Self.Scalar.RawSignificand: FixedWidthInteger {
    public init(identityMatrixOfSize size: Int) {
        self.init(unsafeUninitializedShape: [size, size]) { p, _ in
            for i in 0..<(size * size) { p[i] = (i / size == i % size) ? 1 : 0 }
        }
    }

    public init(randomScalarsIn range: Range<Self.Scalar>, shape: [Int]) {
        self.init(unsafeUninitializedShape: shape) { p, _ in
            for i in 0..<p.count { p[i] = Self.Scalar.random(in: range) }
        }
    }
}

extension MLShapedArrayProtocol where Self.Scalar: FixedWidthInteger {
    public init(identityMatrixOfSize size: Int) {
        self.init(unsafeUninitializedShape: [size, size]) { p, _ in
            for i in 0..<(size * size) { p[i] = (i / size == i % size) ? 1 : 0 }
        }
    }

    public init(randomScalarsIn range: Range<Self.Scalar>, shape: [Int]) {
        self.init(unsafeUninitializedShape: shape) { p, _ in
            for i in 0..<p.count { p[i] = Self.Scalar.random(in: range) }
        }
    }
}

extension MLShapedArrayProtocol {
    public init(arrayLiteral elements: Self.Scalar...) {
        self.init(scalars: elements, shape: [elements.count])
    }

    public init(repeating value: Self.Scalar, shape: [Int]) {
        self.init(unsafeUninitializedShape: shape) { p, _ in
            if let b = p.baseAddress { b.initialize(repeating: value, count: p.count) }
        }
    }

    public init<S>(scalars: S, shape: [Int]) where S: Sequence, Self.Scalar == S.Element {
        let vals = Array(scalars)
        precondition(vals.count == _mlScalarCount(shape), "MLShapedArray: \(vals.count) escalares para a forma \(shape)")
        self.init(unsafeUninitializedShape: shape) { p, _ in
            if let b = p.baseAddress { vals.withUnsafeBufferPointer { s in b.initialize(from: s.baseAddress!, count: s.count) } }
        }
    }

    public init(bytesNoCopy bytes: UnsafeRawPointer, shape: [Int], deallocator: Data.Deallocator) {
        self.init(bytesNoCopy: bytes, shape: shape, strides: _mlContiguousStrides(shape), deallocator: deallocator)
    }
}

extension MLShapedArrayProtocol {
    public init<T>(converting source: T) where T: MLShapedArrayProtocol {
        let vals = source._view.scalars.map { _mlScalarFromDouble(_mlScalarToDouble($0), as: Self.Scalar.self) }
        self.init(scalars: vals, shape: source.shape)
    }

    public init(_ multiArray: MLMultiArray) {
        let v = _MLShapedView<Self.Scalar>.fromMultiArray(multiArray, converting: false)
        self.init(scalars: v.scalars, shape: v.shape)
    }

    public init(converting multiArray: MLMultiArray) {
        let v = _MLShapedView<Self.Scalar>.fromMultiArray(multiArray, converting: true)
        self.init(scalars: v.scalars, shape: v.shape)
    }
}

// ---------------------------------------------------------------- MLShapedArray

public struct MLShapedArray<Scalar>: MLShapedArrayProtocol, @unchecked Sendable where Scalar: MLShapedArrayScalar {
    public typealias ArrayLiteralElement = Scalar
    public typealias SubSequence = MLShapedArraySlice<Scalar>
    public typealias Element = MLShapedArraySlice<Scalar>
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<MLShapedArray<Scalar>>

    internal var _v: _MLShapedView<Scalar>

    internal init(_view v: _MLShapedView<Scalar>) { _v = v }

    public init(bytesNoCopy bytes: UnsafeRawPointer, shape: [Int], strides: [Int], deallocator: Data.Deallocator) {
        _v = .noCopy(bytes: bytes, shape: shape, strides: strides, deallocator: deallocator)
    }

    public init(data: Data, shape: [Int], strides: [Int]) {
        _v = .fromData(data, shape: shape, strides: strides)
    }

    public init(unsafeUninitializedShape shape: [Int], initializingWith initializer: (_ ptr: inout UnsafeMutableBufferPointer<Scalar>, _ strides: [Int]) throws -> Void) rethrows {
        _v = try .uninitialized(shape: shape, initializer)
    }

    public init(scalar: Scalar) {
        _v = _MLShapedView(scalars: [scalar], shape: [])
    }

    public init<S>(scalars: S, shape: [Int]) where Scalar == S.Element, S: Sequence {
        _v = _MLShapedView(scalars: Array(scalars), shape: shape)
    }

    public init<S>(concatenating shapedArrays: S, alongAxis: Int) where Scalar == S.Element.Scalar, S: Sequence, S.Element: MLShapedArrayProtocol {
        _v = .concatenating(shapedArrays, axis: alongAxis)
    }

    public init(_ multiArray: MLMultiArray) {
        _v = .fromMultiArray(multiArray, converting: false)
    }

    public var shape: [Int] { _v.shape }

    public var strides: [Int] { _v.strides }

    public func withUnsafeShapedBufferPointer<R>(_ body: (_ ptr: UnsafeBufferPointer<Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R {
        try _v.withBuffer(body)
    }

    public mutating func withUnsafeMutableShapedBufferPointer<R>(_ body: (inout UnsafeMutableBufferPointer<Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R {
        try _v.withMutableBuffer(body)
    }
}

extension MLShapedArray: CustomStringConvertible {
    public var description: String { _v.description(typeName: "MLShapedArray") }
}

extension MLShapedArray {
    public var indices: Range<Int> { 0..<(shape.first ?? 0) }

    public var startIndex: Int { 0 }

    public var endIndex: Int { shape.first ?? 0 }

    public subscript(index: Int) -> MLShapedArraySlice<Scalar> {
        get { MLShapedArraySlice(_view: _v.leading([index])) }
        set { _v.assign(newValue._v) { $0.leading([index]) } }
    }

    public subscript<C>(indices: C) -> MLShapedArraySlice<Scalar> where C: Collection, C.Element == Int {
        get { MLShapedArraySlice(_view: _v.leading(Array(indices))) }
        set { let ix = Array(indices); _v.assign(newValue._v) { $0.leading(ix) } }
    }

    public subscript<C>(scalarAt indices: C) -> Scalar where C: Collection, C.Element == Int {
        get { _v.storage.base[_v.offset(of: Array(indices))] }
        set {
            _v.makeUnique()
            _v.storage.base[_v.offset(of: Array(indices))] = newValue
        }
    }

    public subscript<C>(sliceRanges: C) -> MLShapedArraySlice<Scalar> where C: Collection, C.Element == Range<Int> {
        get { MLShapedArraySlice(_view: _v.ranged(Array(sliceRanges))) }
        set { let r = Array(sliceRanges); _v.assign(newValue._v) { $0.ranged(r) } }
    }
}

extension MLShapedArray {
    public init(data: Data, shape: [Int]) {
        self.init(data: data, shape: shape, strides: _mlContiguousStrides(shape))
    }
}

// remodelagem: o resultado é contíguo (cópia quando a vista não é)
internal func _mlReshaped<Scalar>(_ v: _MLShapedView<Scalar>, _ newShape: [Int]) -> _MLShapedView<Scalar> {
    var shape = newShape
    if let k = shape.firstIndex(of: -1) {
        let known = shape.enumerated().filter { $0.offset != k }.map { $0.element }.reduce(1, *)
        shape[k] = known == 0 ? 0 : v.count / known
    }
    precondition(_mlScalarCount(shape) == v.count, "MLShapedArray: forma \(newShape) incompatível com \(v.count) escalares")
    if v.isContiguous { return _MLShapedView(storage: v.storage, offset: v.offset, shape: shape, strides: _mlContiguousStrides(shape)) }
    return _MLShapedView(scalars: v.scalars, shape: shape)
}

internal func _mlTransposed<Scalar>(_ v: _MLShapedView<Scalar>, _ axes: [Int]?) -> _MLShapedView<Scalar> {
    let perm = axes ?? Array((0..<v.shape.count).reversed())
    precondition(perm.count == v.shape.count && Set(perm) == Set(0..<v.shape.count), "MLShapedArray: permutação \(perm) inválida")
    return _MLShapedView(storage: v.storage, offset: v.offset, shape: perm.map { v.shape[$0] }, strides: perm.map { v.strides[$0] })
}

internal func _mlExpanding<Scalar>(_ v: _MLShapedView<Scalar>, _ axis: Int) -> _MLShapedView<Scalar> {
    let ax = axis < 0 ? axis + v.shape.count + 1 : axis
    precondition(ax >= 0 && ax <= v.shape.count, "MLShapedArray: eixo \(axis) fora do posto")
    var sh = v.shape, st = v.strides
    sh.insert(1, at: ax)
    st.insert(ax < v.strides.count ? v.strides[ax] * Swift.max(v.shape[ax], 1) : 1, at: ax)
    return _MLShapedView(storage: v.storage, offset: v.offset, shape: sh, strides: st)
}

internal func _mlSqueezing<Scalar>(_ v: _MLShapedView<Scalar>) -> _MLShapedView<Scalar> {
    var sh = [Int](), st = [Int]()
    for a in 0..<v.shape.count where v.shape[a] != 1 { sh.append(v.shape[a]); st.append(v.strides[a]) }
    return _MLShapedView(storage: v.storage, offset: v.offset, shape: sh, strides: st)
}

extension MLShapedArray {
    public func reshaped(to newShape: [Int]) -> MLShapedArray<Scalar> { MLShapedArray(_view: _mlReshaped(_v, newShape)) }

    public func squeezingShape() -> MLShapedArray<Scalar> { MLShapedArray(_view: _mlSqueezing(_v)) }

    public func expandingShape(at axis: Int) -> MLShapedArray<Scalar> { MLShapedArray(_view: _mlExpanding(_v, axis)) }

    public func transposed() -> MLShapedArray<Scalar> { MLShapedArray(_view: _mlTransposed(_v, nil)) }

    public func transposed(permutation axes: [Int]) -> MLShapedArray<Scalar> { MLShapedArray(_view: _mlTransposed(_v, axes)) }
}

public enum MLShapedArrayBufferLayout: Sendable {
    case firstMajorContiguous
    case lastMajorContiguous
    case strides(_: [Int])
}

extension MLShapedArray {
    public func changingLayout(to bufferLayout: MLShapedArrayBufferLayout) -> MLShapedArray<Scalar> {
        MLShapedArray(_view: _v.relayout(bufferLayout))
    }

    public mutating func withUnsafeMutableShapedBufferPointer<R>(using bufferLayout: MLShapedArrayBufferLayout, _ body: (_ ptr: inout UnsafeMutableBufferPointer<Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R {
        _v = _v.relayout(bufferLayout)
        return try _v.withMutableBuffer(body)
    }
}

// ---------------------------------------------------------------- MLShapedArraySlice

public struct MLShapedArraySlice<Scalar>: MLShapedArrayProtocol, @unchecked Sendable where Scalar: MLShapedArrayScalar {
    public typealias ArrayLiteralElement = Scalar
    public typealias SubSequence = MLShapedArraySlice<Scalar>
    public typealias Element = MLShapedArraySlice<Scalar>
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<MLShapedArraySlice<Scalar>>

    internal var _v: _MLShapedView<Scalar>

    public let shape: [Int]

    internal init(_view v: _MLShapedView<Scalar>) {
        _v = v
        shape = v.shape
    }

    public init(bytesNoCopy bytes: UnsafeRawPointer, shape: [Int], strides: [Int], deallocator: Data.Deallocator) {
        self.init(_view: .noCopy(bytes: bytes, shape: shape, strides: strides, deallocator: deallocator))
    }

    public init(unsafeUninitializedShape shape: [Int], initializingWith initializer: (_ ptr: inout UnsafeMutableBufferPointer<Scalar>, _ strides: [Int]) throws -> Void) rethrows {
        self.init(_view: try .uninitialized(shape: shape, initializer))
    }

    public init(scalar: Scalar) {
        self.init(_view: _MLShapedView(scalars: [scalar], shape: []))
    }

    public init(data: Data, shape: [Int], strides: [Int]) {
        self.init(_view: .fromData(data, shape: shape, strides: strides))
    }

    public init<S>(scalars: S, shape: [Int]) where Scalar == S.Element, S: Sequence {
        self.init(_view: _MLShapedView(scalars: Array(scalars), shape: shape))
    }

    public init<S>(concatenating shapedArrays: S, alongAxis: Int) where Scalar == S.Element.Scalar, S: Sequence, S.Element: MLShapedArrayProtocol {
        self.init(_view: .concatenating(shapedArrays, axis: alongAxis))
    }

    public init(_ multiArray: MLMultiArray) {
        self.init(_view: .fromMultiArray(multiArray, converting: false))
    }

    public var strides: [Int] { _v.strides }

    public subscript<C>(sliceRanges: C) -> MLShapedArraySlice<Scalar> where C: Collection, C.Element == Range<Int> {
        get { MLShapedArraySlice(_view: _v.ranged(Array(sliceRanges))) }
        set { let r = Array(sliceRanges); _v.assign(newValue._v) { $0.ranged(r) } }
    }

    public func withUnsafeShapedBufferPointer<R>(_ body: (_ ptr: UnsafeBufferPointer<Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R {
        try _v.withBuffer(body)
    }

    public mutating func withUnsafeMutableShapedBufferPointer<R>(_ body: (_ ptr: inout UnsafeMutableBufferPointer<Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R {
        try _v.withMutableBuffer(body)
    }
}

extension MLShapedArraySlice {
    public var startIndex: Int { 0 }

    public var endIndex: Int { shape.first ?? 0 }

    public subscript<C>(indices: C) -> MLShapedArraySlice<Scalar> where C: Collection, C.Element == Int {
        get { MLShapedArraySlice(_view: _v.leading(Array(indices))) }
        set { let ix = Array(indices); _v.assign(newValue._v) { $0.leading(ix) } }
    }

    public subscript<C>(scalarAt indices: C) -> Scalar where C: Collection, C.Element == Int {
        get { _v.storage.base[_v.offset(of: Array(indices))] }
        set {
            _v.makeUnique()
            _v.storage.base[_v.offset(of: Array(indices))] = newValue
        }
    }
}

extension MLShapedArraySlice {
    public init(data: Data, shape: [Int]) {
        self.init(data: data, shape: shape, strides: _mlContiguousStrides(shape))
    }
}

extension MLShapedArraySlice {
    public func reshaped(to newShape: [Int]) -> MLShapedArraySlice<Scalar> { MLShapedArraySlice(_view: _mlReshaped(_v, newShape)) }

    public func squeezingShape() -> MLShapedArraySlice<Scalar> { MLShapedArraySlice(_view: _mlSqueezing(_v)) }

    public func expandingShape(at axis: Int) -> MLShapedArraySlice<Scalar> { MLShapedArraySlice(_view: _mlExpanding(_v, axis)) }

    public func transposed() -> MLShapedArraySlice<Scalar> { MLShapedArraySlice(_view: _mlTransposed(_v, nil)) }

    public func transposed(permutation axes: [Int]) -> MLShapedArraySlice<Scalar> { MLShapedArraySlice(_view: _mlTransposed(_v, axes)) }
}

extension MLShapedArraySlice {
    public func changingLayout(to bufferLayout: MLShapedArrayBufferLayout) -> MLShapedArraySlice<Scalar> {
        MLShapedArraySlice(_view: _v.relayout(bufferLayout))
    }

    public mutating func withUnsafeMutableShapedBufferPointer<R>(using bufferLayout: MLShapedArrayBufferLayout, _ body: (_ ptr: inout UnsafeMutableBufferPointer<Scalar>, _ shape: [Int], _ strides: [Int]) throws -> R) rethrows -> R {
        _v = _v.relayout(bufferLayout)
        return try _v.withMutableBuffer(body)
    }
}

// ---------------------------------------------------------------- Codable e Equatable

private enum _MLShapedArrayCodingKeys: String, CodingKey {
    case shape, scalars
}

extension MLShapedArray: Encodable where Scalar: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MLShapedArrayCodingKeys.self)
        try c.encode(shape, forKey: .shape)
        try c.encode(scalars, forKey: .scalars)
    }
}

extension MLShapedArray: Decodable where Scalar: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _MLShapedArrayCodingKeys.self)
        let shape = try c.decode([Int].self, forKey: .shape)
        let vals = try c.decode([Scalar].self, forKey: .scalars)
        guard vals.count == _mlScalarCount(shape) else {
            throw DecodingError.dataCorruptedError(forKey: .scalars, in: c, debugDescription: "scalar count does not match the shape")
        }
        self.init(_view: _MLShapedView(scalars: vals, shape: shape))
    }
}

extension MLShapedArraySlice: Encodable where Scalar: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MLShapedArrayCodingKeys.self)
        try c.encode(shape, forKey: .shape)
        try c.encode(scalars, forKey: .scalars)
    }
}

extension MLShapedArraySlice: Decodable where Scalar: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _MLShapedArrayCodingKeys.self)
        let shape = try c.decode([Int].self, forKey: .shape)
        let vals = try c.decode([Scalar].self, forKey: .scalars)
        guard vals.count == _mlScalarCount(shape) else {
            throw DecodingError.dataCorruptedError(forKey: .scalars, in: c, debugDescription: "scalar count does not match the shape")
        }
        self.init(_view: _MLShapedView(scalars: vals, shape: shape))
    }
}

extension MLShapedArray: Equatable where Scalar: Equatable {
    public static func == (lhs: MLShapedArray<Scalar>, rhs: MLShapedArray<Scalar>) -> Bool {
        lhs.shape == rhs.shape && lhs.scalars == rhs.scalars
    }
}

extension MLShapedArraySlice: Equatable where Scalar: Equatable {
    public static func == (lhs: MLShapedArraySlice<Scalar>, rhs: MLShapedArraySlice<Scalar>) -> Bool {
        lhs.shape == rhs.shape && lhs.scalars == rhs.scalars
    }
}

// ---------------------------------------------------------------- MLMultiArray

internal func _mlMultiArrayError(_ msg: String) -> NSError {
    let info: [String: Any] = ["NSLocalizedDescription": msg]
    return NSError(domain: "com.apple.CoreML"._bridgeToObjectiveC(), code: MLModelError.generic.rawValue, userInfo: info._bridgeToObjectiveC())
}

extension MLMultiArray {
    internal func _fill(from values: [Double]) {
        let t = dataType, es = _mlElementSize(t)
        let shape = _mlInts(self.shape), strides = _mlInts(self.strides)
        let p = dataPointer
        var i = 0
        _mlForEachOffset(shape, strides) { _mlStore(p + $0 * es, t, values[i]); i += 1 }
    }

    internal var _doubles: [Double] {
        let t = dataType, es = _mlElementSize(t)
        let shape = _mlInts(self.shape), strides = _mlInts(self.strides)
        let p = UnsafeRawPointer(dataPointer)
        var out = [Double]()
        _mlForEachOffset(shape, strides) { out.append(_mlLoad(p + $0 * es, t)) }
        return out
    }

    public convenience init<C>(_ data: C) throws where C: Collection, C.Element: FixedWidthInteger {
        try self.init(shape: _mlNumbers([data.count]), dataType: .int32)
        _fill(from: data.map { Double($0) })
    }

    public convenience init<C>(_ data: C) throws where C: Collection, C.Element == Float {
        try self.init(shape: _mlNumbers([data.count]), dataType: .float32)
        _fill(from: data.map { Double($0) })
    }

    public convenience init<C>(_ data: C) throws where C: Collection, C.Element == Double {
        try self.init(shape: _mlNumbers([data.count]), dataType: .double)
        _fill(from: Array(data))
    }

    public convenience init(shape: [Int], dataType: MLMultiArrayDataType, strides: [Int]) {
        self.init(__shape: _mlNumbers(shape), dataType: dataType, strides: _mlNumbers(strides))
    }

    public convenience init<ShapedArray>(_ shapedArray: ShapedArray) where ShapedArray: MLShapedArrayProtocol {
        let sh = shapedArray.shape
        try! self.init(shape: _mlNumbers(sh), dataType: ShapedArray.Scalar.multiArrayDataType)
        _fill(from: shapedArray._view.scalars.map { _mlScalarToDouble($0) })
    }

    public func withUnsafeBytes<R>(_ body: (_ ptr: UnsafeRawBufferPointer) throws -> R) rethrows -> R {
        let ext = _mlExtent(_mlInts(shape), _mlInts(strides)) * _mlElementSize(dataType)
        return try withExtendedLifetime(self) { try body(UnsafeRawBufferPointer(start: dataPointer, count: ext)) }
    }

    public func withUnsafeMutableBytes<R>(_ body: (_ ptr: UnsafeMutableRawBufferPointer, _ strides: [Int]) throws -> R) rethrows -> R {
        let st = _mlInts(strides)
        let ext = _mlExtent(_mlInts(shape), st) * _mlElementSize(dataType)
        return try withExtendedLifetime(self) { try body(UnsafeMutableRawBufferPointer(start: dataPointer, count: ext), st) }
    }

    public func withUnsafeBufferPointer<S, R>(ofType type: S.Type, _ body: (_ ptr: UnsafeBufferPointer<S>) throws -> R) rethrows -> R where S: MLShapedArrayScalar {
        precondition(S.multiArrayDataType == dataType, "MLMultiArray.withUnsafeBufferPointer: o tipo \(S.self) não é o tipo de dado do array")
        let ext = _mlExtent(_mlInts(shape), _mlInts(strides))
        return try withExtendedLifetime(self) {
            try body(UnsafeBufferPointer(start: dataPointer.assumingMemoryBound(to: S.self), count: ext))
        }
    }

    public func withUnsafeMutableBufferPointer<S, R>(ofType type: S.Type, _ body: (_ ptr: UnsafeMutableBufferPointer<S>, _ strides: [Int]) throws -> R) rethrows -> R where S: MLShapedArrayScalar {
        precondition(S.multiArrayDataType == dataType, "MLMultiArray.withUnsafeMutableBufferPointer: o tipo \(S.self) não é o tipo de dado do array")
        let st = _mlInts(strides)
        let ext = _mlExtent(_mlInts(shape), st)
        return try withExtendedLifetime(self) {
            try body(UnsafeMutableBufferPointer(start: dataPointer.assumingMemoryBound(to: S.self), count: ext), st)
        }
    }
}

internal func _mlBufferCheck<Element>(_ m: MLMultiArray, _: Element.Type) throws -> Int {
    let ok: Bool
    switch m.dataType {
    case .double: ok = Element.self == Double.self
    case .float32: ok = Element.self == Float.self
    case .int32: ok = Element.self == Int32.self
    case .int8: ok = Element.self == Int8.self
    case .float16: ok = MemoryLayout<Element>.size == 2
    @unknown default: ok = false
    }
    guard ok else { throw _mlMultiArrayError("The element type does not match the data type of the multi-array.") }
    return _mlExtent(_mlInts(m.shape), _mlInts(m.strides))
}

extension UnsafeBufferPointer {
    public init(_ multiArray: MLMultiArray) throws {
        let n = try _mlBufferCheck(multiArray, Element.self)
        self.init(start: UnsafePointer(multiArray.dataPointer.assumingMemoryBound(to: Element.self)), count: n)
    }
}

extension UnsafeMutableBufferPointer {
    public init(_ multiArray: MLMultiArray) throws {
        let n = try _mlBufferCheck(multiArray, Element.self)
        self.init(start: multiArray.dataPointer.assumingMemoryBound(to: Element.self), count: n)
    }
}

// ---------------------------------------------------------------- MLFeatureValue

extension MLFeatureValue {
    public convenience init<Scalar>(shapedArray: MLShapedArray<Scalar>) where Scalar: MLShapedArrayScalar {
        self.init(multiArray: MLMultiArray(shapedArray))
    }

    public func shapedArrayValue<Scalar>(of type: Scalar.Type) -> MLShapedArray<Scalar>? where Scalar: MLShapedArrayScalar {
        guard self.type == .multiArray, let m = multiArrayValue, m.dataType == Scalar.multiArrayDataType else { return nil }
        return MLShapedArray<Scalar>(m)
    }
}
