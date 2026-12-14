// mOS — CoreML (onda 9): MLTensor, o tensor multidimensional do CoreML, com as operações calculadas de verdade na
// CPU. Assinaturas do CoreML.swiftinterface do SDK; implementação própria.
//
// O tensor guarda a forma, o tipo escalar e os valores contíguos (linha a linha) num [Double]: os oito tipos do
// MLTensorScalar (Int8/16/32, UInt8/16/32, Float e Bool) cabem nele sem perda, e cada resultado é normalizado para o
// tipo do tensor (Float arredonda para precisão simples; inteiros truncam em direção a zero e saturam nos limites;
// Bool vira 0/1). As operações binárias seguem a difusão (broadcasting) do NumPy; os redimensionamentos e a banda
// atuam nos dois últimos eixos (altura e largura), como os operadores do programa ML que o MLTensor usa no macOS.
// Sem GPU nem Neural Engine no mOS: toda política de cálculo (MLComputePolicy) roda na CPU.

@_exported import CoreML
import Foundation
import Darwin

// ---------------------------------------------------------------- tipo escalar

public protocol MLTensorScalar: Sendable {}

extension Int8: MLTensorScalar {}
extension Int16: MLTensorScalar {}
extension Int32: MLTensorScalar {}
extension UInt8: MLTensorScalar {}
extension UInt16: MLTensorScalar {}
extension UInt32: MLTensorScalar {}
extension Float: MLTensorScalar {}
extension Bool: MLTensorScalar {}

internal enum _MLTensorKind: Sendable, Equatable {
    case int8, int16, int32, uint8, uint16, uint32, float, bool

    init(_ t: any MLTensorScalar.Type) {
        switch ObjectIdentifier(t) {
        case ObjectIdentifier(Int8.self): self = .int8
        case ObjectIdentifier(Int16.self): self = .int16
        case ObjectIdentifier(Int32.self): self = .int32
        case ObjectIdentifier(UInt8.self): self = .uint8
        case ObjectIdentifier(UInt16.self): self = .uint16
        case ObjectIdentifier(UInt32.self): self = .uint32
        case ObjectIdentifier(Float.self): self = .float
        case ObjectIdentifier(Bool.self): self = .bool
        default: preconditionFailure("MLTensor: tipo escalar sem suporte: \(t)")
        }
    }

    var type: any MLTensorScalar.Type {
        switch self {
        case .int8: return Int8.self
        case .int16: return Int16.self
        case .int32: return Int32.self
        case .uint8: return UInt8.self
        case .uint16: return UInt16.self
        case .uint32: return UInt32.self
        case .float: return Float.self
        case .bool: return Bool.self
        }
    }

    var byteSize: Int {
        switch self {
        case .int8, .uint8, .bool: return 1
        case .int16, .uint16: return 2
        case .int32, .uint32, .float: return 4
        }
    }

    var isFloat: Bool { self == .float }

    func normalize(_ x: Double) -> Double {
        switch self {
        case .float: return Double(Float(x))
        case .bool: return x != 0 && !x.isNaN ? 1 : 0
        case .int8: return _mlClampInt(x, -128, 127)
        case .int16: return _mlClampInt(x, -32768, 32767)
        case .int32: return _mlClampInt(x, -2147483648, 2147483647)
        case .uint8: return _mlClampInt(x, 0, 255)
        case .uint16: return _mlClampInt(x, 0, 65535)
        case .uint32: return _mlClampInt(x, 0, 4294967295)
        }
    }

    func load(_ p: UnsafeRawPointer) -> Double {
        switch self {
        case .int8: return Double(p.loadUnaligned(as: Int8.self))
        case .int16: return Double(p.loadUnaligned(as: Int16.self))
        case .int32: return Double(p.loadUnaligned(as: Int32.self))
        case .uint8: return Double(p.loadUnaligned(as: UInt8.self))
        case .uint16: return Double(p.loadUnaligned(as: UInt16.self))
        case .uint32: return Double(p.loadUnaligned(as: UInt32.self))
        case .float: return Double(p.loadUnaligned(as: Float.self))
        case .bool: return p.loadUnaligned(as: UInt8.self) != 0 ? 1 : 0
        }
    }

    // tipo comum de duas entradas: Float vence; tipos iguais ficam; senão o da esquerda
    static func common(_ a: _MLTensorKind, _ b: _MLTensorKind) -> _MLTensorKind {
        if a == b { return a }
        if a == .float || b == .float { return .float }
        if a == .bool { return b }
        return a
    }
}

// ---------------------------------------------------------------- funções matemáticas (libm)

@inline(__always) internal func _mlExp(_ x: Double) -> Double { Darwin.exp(x) }
@inline(__always) internal func _mlLog(_ x: Double) -> Double { Darwin.log(x) }
@inline(__always) internal func _mlPow(_ x: Double, _ y: Double) -> Double { Darwin.pow(x, y) }
@inline(__always) internal func _mlSqrt(_ x: Double) -> Double { x.squareRoot() }

// ---------------------------------------------------------------- tensor

public struct MLTensor: Sendable {
    internal let _shape: [Int]
    internal let _kind: _MLTensorKind
    internal let _scalars: [Double]

    internal init(_shape: [Int], kind: _MLTensorKind, scalars: [Double], normalized: Bool = false) {
        precondition(_shape.allSatisfy { $0 >= 0 }, "MLTensor: forma com dimensão negativa: \(_shape)")
        precondition(scalars.count == _mlScalarCount(_shape), "MLTensor: \(scalars.count) escalares para a forma \(_shape)")
        self._shape = _shape
        self._kind = kind
        self._scalars = normalized ? scalars : scalars.map { kind.normalize($0) }
    }
}

extension MLTensor {
    public var rank: Int { _shape.count }

    public var shape: [Int] { _shape }

    public var scalarCount: Int { _scalars.count }

    public var isScalar: Bool { _shape.isEmpty }

    public var scalarType: any MLTensorScalar.Type { _kind.type }
}

extension MLTensor: CustomStringConvertible {
    public var description: String { "MLTensor(shape: \(_shape), scalarType: \(_kind.type))" }
}

extension MLTensor: CustomReflectable {
    public var customMirror: Mirror {
        Mirror(self, children: ["shape": _shape, "scalarType": _kind.type], displayStyle: .struct)
    }
}

// ---------------------------------------------------------------- utilitários internos

// percorre uma forma com dois conjuntos de passos (deslocamentos de duas entradas)
internal func _mlForEach2(_ shape: [Int], _ sa: [Int], _ sb: [Int], _ body: (Int, Int) -> Void) {
    let n = _mlScalarCount(shape)
    if n == 0 { return }
    let r = shape.count
    if r == 0 { body(0, 0); return }
    var idx = [Int](repeating: 0, count: r)
    var oa = 0, ob = 0
    for _ in 0..<n {
        body(oa, ob)
        var a = r - 1
        while a >= 0 {
            idx[a] += 1
            oa += sa[a]
            ob += sb[a]
            if idx[a] < shape[a] { break }
            oa -= sa[a] * idx[a]
            ob -= sb[a] * idx[a]
            idx[a] = 0
            a -= 1
        }
    }
}

internal func _mlBroadcastShape(_ a: [Int], _ b: [Int]) -> [Int] {
    let r = Swift.max(a.count, b.count)
    var out = [Int](repeating: 1, count: r)
    for i in 0..<r {
        let x = i - (r - a.count) >= 0 ? a[i - (r - a.count)] : 1
        let y = i - (r - b.count) >= 0 ? b[i - (r - b.count)] : 1
        precondition(x == y || x == 1 || y == 1, "MLTensor: formas \(a) e \(b) não são compatíveis para difusão")
        out[i] = x == 1 ? y : x
    }
    return out
}

// passos de uma entrada de forma `s` difundida para `out` (0 nos eixos difundidos)
internal func _mlBroadcastStrides(_ s: [Int], to out: [Int]) -> [Int] {
    let st = _mlContiguousStrides(s)
    var r = [Int](repeating: 0, count: out.count)
    for i in 0..<out.count {
        let j = i - (out.count - s.count)
        if j >= 0 && s[j] != 1 { r[i] = st[j] }
    }
    return r
}

extension MLTensor {
    internal func _ax(_ a: Int, rank r: Int? = nil) -> Int {
        let rk = r ?? rank
        let v = a < 0 ? a + rk : a
        precondition(v >= 0 && v < Swift.max(rk, 1), "MLTensor: eixo \(a) fora do posto \(rk)")
        return v
    }

    internal func _map(_ kind: _MLTensorKind? = nil, _ f: (Double) -> Double) -> MLTensor {
        MLTensor(_shape: _shape, kind: kind ?? _kind, scalars: _scalars.map(f))
    }

    internal func _broadcasted(to out: [Int]) -> [Double] {
        if out == _shape { return _scalars }
        let st = _mlBroadcastStrides(_shape, to: out)
        var r = [Double]()
        r.reserveCapacity(_mlScalarCount(out))
        let v = _scalars
        _mlForEachOffset(out, st) { r.append(v[$0]) }
        return r
    }

    internal static func _binary(_ a: MLTensor, _ b: MLTensor, kind: _MLTensorKind, _ f: (Double, Double) -> Double) -> MLTensor {
        let out = _mlBroadcastShape(a._shape, b._shape)
        let sa = _mlBroadcastStrides(a._shape, to: out), sb = _mlBroadcastStrides(b._shape, to: out)
        var r = [Double]()
        r.reserveCapacity(_mlScalarCount(out))
        let va = a._scalars, vb = b._scalars
        _mlForEach2(out, sa, sb) { r.append(f(va[$0], vb[$1])) }
        return MLTensor(_shape: out, kind: kind, scalars: r)
    }

    internal static func _scalarTensor<S: MLTensorScalar>(_ v: S, like t: MLTensor) -> MLTensor {
        MLTensor(_shape: [], kind: t._kind, scalars: [_mlScalarToDouble(v)])
    }

    internal static func _arith(_ a: MLTensor, _ b: MLTensor, _ f: (Double, Double) -> Double) -> MLTensor {
        _binary(a, b, kind: .common(a._kind, b._kind), f)
    }

    // decomposição (antes, eixo, depois) para as operações ao longo de um eixo
    internal func _split3(_ ax: Int) -> (outer: Int, n: Int, inner: Int) {
        (_shape[..<ax].reduce(1, *), _shape[ax], _shape[(ax + 1)...].reduce(1, *))
    }

    // redução ao longo de eixos (nil = todos)
    internal func _reduce(_ axes: [Int]?, keepRank: Bool, kind: _MLTensorKind? = nil, initial: Double,
                          _ f: (Double, Double) -> Double, finish: ((Double, Int) -> Double)? = nil) -> MLTensor {
        let set = Set((axes ?? Array(0..<rank)).map { _ax($0) })
        var keep = _shape
        for a in set { keep[a] = 1 }
        let outShape = keepRank ? keep : _shape.enumerated().filter { !set.contains($0.offset) }.map { $0.element }
        let outStrides = _mlContiguousStrides(keep).enumerated().map { set.contains($0.offset) ? 0 : $0.element }
        let n = _mlScalarCount(keep)
        var acc = [Double](repeating: initial, count: n)
        let v = _scalars
        _mlForEach2(_shape, _mlContiguousStrides(_shape), outStrides) { i, o in acc[o] = f(acc[o], v[i]) }
        let count = set.reduce(1) { $0 * _shape[$1] }
        if let fin = finish { acc = acc.map { fin($0, count) } }
        return MLTensor(_shape: outShape, kind: kind ?? _kind, scalars: acc)
    }

    internal func _argReduce(_ axis: Int?, keepRank: Bool, better: (Double, Double) -> Bool) -> MLTensor {
        if axis == nil {
            var best = 0
            for i in 0..<_scalars.count where better(_scalars[i], _scalars[best]) { best = i }
            return MLTensor(_shape: [], kind: .int32, scalars: [Double(_scalars.isEmpty ? 0 : best)])
        }
        let ax = _ax(axis!)
        let (outer, n, inner) = _split3(ax)
        var r = [Double]()
        r.reserveCapacity(outer * inner)
        for o in 0..<outer {
            for i in 0..<inner {
                var best = 0
                for k in 1..<Swift.max(n, 1) where better(_scalars[(o * n + k) * inner + i], _scalars[(o * n + best) * inner + i]) { best = k }
                r.append(Double(best))
            }
        }
        var sh = _shape
        if keepRank { sh[ax] = 1 } else { sh.remove(at: ax) }
        return MLTensor(_shape: sh, kind: .int32, scalars: r)
    }
}

// ---------------------------------------------------------------- lógica

extension MLTensor {
    prefix public static func .! (rhs: MLTensor) -> MLTensor {
        rhs._map(.bool) { $0 == 0 ? 1 : 0 }
    }
}

extension MLTensor {
    public static func .& (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _binary(lhs, rhs, kind: .bool) { ($0 != 0 && $1 != 0) ? 1 : 0 } }

    public static func .| (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _binary(lhs, rhs, kind: .bool) { ($0 != 0 || $1 != 0) ? 1 : 0 } }

    public static func .^ (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _binary(lhs, rhs, kind: .bool) { (($0 != 0) != ($1 != 0)) ? 1 : 0 } }
}

extension MLTensor {
    public func all(keepRank: Bool = false) -> MLTensor { all(alongAxes: Array(0..<rank), keepRank: keepRank) }

    public func all(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { all(alongAxes: axes, keepRank: keepRank) }

    public func all(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor {
        _reduce(axes, keepRank: keepRank, kind: .bool, initial: 1) { ($0 != 0 && $1 != 0) ? 1 : 0 }
    }

    public func any(keepRank: Bool = false) -> MLTensor { any(alongAxes: Array(0..<rank), keepRank: keepRank) }

    public func any(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { any(alongAxes: axes, keepRank: keepRank) }

    public func any(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor {
        _reduce(axes, keepRank: keepRank, kind: .bool, initial: 0) { ($0 != 0 || $1 != 0) ? 1 : 0 }
    }
}

// ---------------------------------------------------------------- tipo e forma

extension MLTensor {
    public func cast(like other: MLTensor) -> MLTensor {
        MLTensor(_shape: _shape, kind: other._kind, scalars: _scalars)
    }

    public func cast<Scalar>(to scalarType: Scalar.Type) -> MLTensor where Scalar: MLTensorScalar {
        MLTensor(_shape: _shape, kind: _MLTensorKind(scalarType), scalars: _scalars)
    }
}

extension MLTensor {
    public func squeezingShape() -> MLTensor {
        MLTensor(_shape: _shape.filter { $0 != 1 }, kind: _kind, scalars: _scalars, normalized: true)
    }

    public func squeezingShape(at axes: Int...) -> MLTensor { squeezingShape(at: axes) }

    public func squeezingShape(at axes: [Int]) -> MLTensor {
        let set = Set(axes.map { _ax($0) })
        for a in set { precondition(_shape[a] == 1, "MLTensor.squeezingShape: o eixo \(a) tem tamanho \(_shape[a])") }
        let sh = _shape.enumerated().filter { !set.contains($0.offset) }.map { $0.element }
        return MLTensor(_shape: sh, kind: _kind, scalars: _scalars, normalized: true)
    }
}

extension MLTensor {
    public func expandingShape(at axes: Int...) -> MLTensor { expandingShape(at: axes) }

    public func expandingShape(at axes: [Int]) -> MLTensor {
        let outRank = rank + axes.count
        let norm = axes.map { $0 < 0 ? $0 + outRank : $0 }.sorted()
        var sh = _shape
        for a in norm {
            precondition(a >= 0 && a <= sh.count, "MLTensor.expandingShape: eixo \(a) fora do posto \(outRank)")
            sh.insert(1, at: a)
        }
        return MLTensor(_shape: sh, kind: _kind, scalars: _scalars, normalized: true)
    }
}

extension MLTensor {
    public func reshaped(to newShape: [Int]) -> MLTensor {
        var sh = newShape
        if let k = sh.firstIndex(of: -1) {
            let known = sh.enumerated().filter { $0.offset != k }.map { $0.element }.reduce(1, *)
            sh[k] = known == 0 ? 0 : scalarCount / known
        }
        precondition(_mlScalarCount(sh) == scalarCount, "MLTensor.reshaped: forma \(newShape) incompatível com \(scalarCount) escalares")
        return MLTensor(_shape: sh, kind: _kind, scalars: _scalars, normalized: true)
    }

    public func flattened() -> MLTensor { reshaped(to: [scalarCount]) }
}

extension MLTensor {
    public func transposed() -> MLTensor { transposed(permutation: Array((0..<rank).reversed())) }

    public func transposed(permutation: Int...) -> MLTensor { transposed(permutation: permutation) }

    public func transposed(permutation: [Int]) -> MLTensor {
        let perm = permutation.map { _ax($0) }
        precondition(perm.count == rank && Set(perm).count == rank, "MLTensor.transposed: permutação \(permutation) inválida")
        let st = _mlContiguousStrides(_shape)
        let outShape = perm.map { _shape[$0] }
        var r = [Double]()
        r.reserveCapacity(scalarCount)
        let v = _scalars
        _mlForEachOffset(outShape, perm.map { st[$0] }) { r.append(v[$0]) }
        return MLTensor(_shape: outShape, kind: _kind, scalars: r, normalized: true)
    }
}

extension MLTensor {
    public func replacing(with replacement: MLTensor, where mask: MLTensor) -> MLTensor {
        let out = _mlBroadcastShape(_mlBroadcastShape(_shape, replacement._shape), mask._shape)
        let a = _broadcasted(to: out), b = replacement._broadcasted(to: out), m = mask._broadcasted(to: out)
        var r = a
        for i in 0..<r.count where m[i] != 0 { r[i] = b[i] }
        return MLTensor(_shape: out, kind: _kind, scalars: r)
    }

    public func replacing(with replacement: some MLTensorScalar, where mask: MLTensor) -> MLTensor {
        replacing(with: MLTensor._scalarTensor(replacement, like: self), where: mask)
    }
}

// ---------------------------------------------------------------- concatenar, empilhar, dividir

extension MLTensor {
    internal static func _concat(_ list: [MLTensor], _ axis: Int) -> MLTensor {
        precondition(!list.isEmpty, "MLTensor: concatenação sem tensores")
        let first = list[0]
        let ax = first._ax(axis)
        var outShape = first._shape
        outShape[ax] = 0
        for t in list {
            precondition(t.rank == first.rank, "MLTensor: postos diferentes na concatenação")
            for d in 0..<first.rank where d != ax {
                precondition(t._shape[d] == first._shape[d], "MLTensor: formas \(t._shape) e \(first._shape) incompatíveis na concatenação")
            }
            outShape[ax] += t._shape[ax]
        }
        let outer = first._shape[..<ax].reduce(1, *)
        var r = [Double]()
        r.reserveCapacity(_mlScalarCount(outShape))
        for o in 0..<outer {
            for t in list {
                let chunk = t._shape[ax...].reduce(1, *)
                r.append(contentsOf: t._scalars[(o * chunk)..<((o + 1) * chunk)])
            }
        }
        let kind = list.dropFirst().reduce(first._kind) { _MLTensorKind.common($0, $1._kind) }
        return MLTensor(_shape: outShape, kind: kind, scalars: r)
    }

    internal static func _stack(_ list: [MLTensor], _ axis: Int) -> MLTensor {
        precondition(!list.isEmpty, "MLTensor: empilhamento sem tensores")
        let r = list[0].rank + 1
        let ax = axis < 0 ? axis + r : axis
        return _concat(list.map { $0.expandingShape(at: [ax]) }, ax)
    }

    public init(concatenating tensors: some Collection<MLTensor>, alongAxis axis: Int = 0) {
        self = MLTensor._concat(Array(tensors), axis)
    }

    public init(stacking tensors: some Collection<MLTensor>, alongAxis axis: Int = 0) {
        self = MLTensor._stack(Array(tensors), axis)
    }

    public func concatenated(with other: MLTensor, alongAxis axis: Int = 0) -> MLTensor {
        MLTensor._concat([self, other], axis)
    }
}

extension MLTensor: ExpressibleByArrayLiteral {
    public typealias ArrayLiteralElement = MLTensor

    public init(arrayLiteral elements: MLTensor...) {
        self = MLTensor._stack(elements, 0)
    }
}

extension MLTensor {
    public init(_ elements: some Collection<MLTensor>, alongAxis axis: Int = 0) {
        self = MLTensor._stack(Array(elements), axis)
    }
}

extension MLTensor {
    internal func _slice(axis ax: Int, _ r: Range<Int>) -> MLTensor {
        let (outer, n, inner) = _split3(ax)
        var out = [Double]()
        out.reserveCapacity(outer * r.count * inner)
        for o in 0..<outer { out.append(contentsOf: _scalars[((o * n + r.lowerBound) * inner)..<((o * n + r.upperBound) * inner)]) }
        var sh = _shape
        sh[ax] = r.count
        return MLTensor(_shape: sh, kind: _kind, scalars: out, normalized: true)
    }

    public func unstacked(alongAxis axis: Int = 0) -> [MLTensor] {
        let ax = _ax(axis)
        return (0..<_shape[ax]).map { _slice(axis: ax, $0..<($0 + 1)).squeezingShape(at: [ax]) }
    }

    public func split(count: Int, alongAxis axis: Int = 0) -> [MLTensor] {
        let ax = _ax(axis)
        precondition(count > 0 && _shape[ax] % count == 0, "MLTensor.split: o eixo \(ax) (\(_shape[ax])) não se divide em \(count) partes")
        return split(sizes: [Int](repeating: _shape[ax] / count, count: count), alongAxis: ax)
    }

    public func split(sizes: [Int], alongAxis axis: Int = 0) -> [MLTensor] {
        let ax = _ax(axis)
        precondition(sizes.reduce(0, +) == _shape[ax], "MLTensor.split: os tamanhos \(sizes) não somam \(_shape[ax])")
        var start = 0
        return sizes.map { s in
            defer { start += s }
            return _slice(axis: ax, start..<(start + s))
        }
    }
}

extension MLTensor {
    public func reversed(alongAxes axes: Int...) -> MLTensor { reversed(alongAxes: axes) }

    public func reversed(alongAxes axes: [Int]) -> MLTensor {
        let set = Set(axes.map { _ax($0) })
        var st = _mlContiguousStrides(_shape)
        var base = 0
        for a in set where _shape[a] > 0 {
            base += (_shape[a] - 1) * st[a]
            st[a] = -st[a]
        }
        var r = [Double]()
        r.reserveCapacity(scalarCount)
        let v = _scalars
        _mlForEachOffset(_shape, st) { r.append(v[base + $0]) }
        return MLTensor(_shape: _shape, kind: _kind, scalars: r, normalized: true)
    }
}

// ---------------------------------------------------------------- redimensionar

extension MLTensor {
    public enum ResizeMethod: Sendable, Hashable {
        case bilinear(alignCorners: Bool = false)
        case nearestNeighbor
    }
}

extension MLTensor.ResizeMethod: CustomStringConvertible {
    public var description: String {
        switch self {
        case .bilinear(let a): return "bilinear(alignCorners: \(a))"
        case .nearestNeighbor: return "nearestNeighbor"
        }
    }
}

extension MLTensor {
    public func resized(to size: (newHeight: Int, newWidth: Int), method: MLTensor.ResizeMethod = .nearestNeighbor) -> MLTensor {
        precondition(rank >= 2, "MLTensor.resized: o tensor precisa de posto 2 ou mais (altura e largura nos dois últimos eixos)")
        precondition(size.newHeight >= 0 && size.newWidth >= 0, "MLTensor.resized: tamanho negativo")
        let h = _shape[rank - 2], w = _shape[rank - 1]
        let oh = size.newHeight, ow = size.newWidth
        let planes = _shape.dropLast(2).reduce(1, *)
        var r = [Double]()
        r.reserveCapacity(planes * oh * ow)
        func src(_ d: Int, _ inN: Int, _ outN: Int, align: Bool) -> Double {
            if align { return outN > 1 ? Double(d) * Double(inN - 1) / Double(outN - 1) : 0 }
            return Swift.max((Double(d) + 0.5) * Double(inN) / Double(Swift.max(outN, 1)) - 0.5, 0)
        }
        for p in 0..<planes {
            let base = p * h * w
            for y in 0..<oh {
                for x in 0..<ow {
                    switch method {
                    case .nearestNeighbor:
                        let sy = Swift.min(h - 1, y * h / Swift.max(oh, 1)), sx = Swift.min(w - 1, x * w / Swift.max(ow, 1))
                        r.append(h > 0 && w > 0 ? _scalars[base + sy * w + sx] : 0)
                    case .bilinear(let align):
                        let fy = src(y, h, oh, align: align), fx = src(x, w, ow, align: align)
                        let y0 = Swift.min(Int(fy), h - 1), x0 = Swift.min(Int(fx), w - 1)
                        let y1 = Swift.min(y0 + 1, h - 1), x1 = Swift.min(x0 + 1, w - 1)
                        let dy = fy - Double(y0), dx = fx - Double(x0)
                        let v00 = _scalars[base + y0 * w + x0], v01 = _scalars[base + y0 * w + x1]
                        let v10 = _scalars[base + y1 * w + x0], v11 = _scalars[base + y1 * w + x1]
                        r.append((v00 * (1 - dx) + v01 * dx) * (1 - dy) + (v10 * (1 - dx) + v11 * dx) * dy)
                    }
                }
            }
        }
        var sh = _shape
        sh[rank - 2] = oh
        sh[rank - 1] = ow
        return MLTensor(_shape: sh, kind: _kind, scalars: r)
    }
}

extension MLTensor {
    public func clamped(to bounds: ClosedRange<Float>) -> MLTensor {
        let lo = Double(bounds.lowerBound), hi = Double(bounds.upperBound)
        return _map { Swift.min(Swift.max($0, lo), hi) }
    }

    public func clamped(to bounds: PartialRangeFrom<Float>) -> MLTensor {
        let lo = Double(bounds.lowerBound)
        return _map { Swift.max($0, lo) }
    }

    public func clamped(to bounds: PartialRangeThrough<Float>) -> MLTensor {
        let hi = Double(bounds.upperBound)
        return _map { Swift.min($0, hi) }
    }
}

extension MLTensor {
    public func softmax(alongAxis axis: Int = -1) -> MLTensor {
        let ax = _ax(axis)
        let (outer, n, inner) = _split3(ax)
        var r = _scalars
        for o in 0..<outer {
            for i in 0..<inner {
                var m = -Double.infinity
                for k in 0..<n { m = Swift.max(m, r[(o * n + k) * inner + i]) }
                var s = 0.0
                for k in 0..<n { let j = (o * n + k) * inner + i; r[j] = _mlExp(r[j] - m); s += r[j] }
                for k in 0..<n { r[(o * n + k) * inner + i] /= s }
            }
        }
        return MLTensor(_shape: _shape, kind: _kind.isFloat ? _kind : .float, scalars: r)
    }
}

// ---------------------------------------------------------------- aritmética

extension MLTensor {
    public static func + (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _arith(lhs, _scalarTensor(rhs, like: lhs), +) }

    public static func + (lhs: some MLTensorScalar & Numeric, rhs: MLTensor) -> MLTensor { _arith(_scalarTensor(lhs, like: rhs), rhs, +) }

    public static func + (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _arith(lhs, rhs, +) }

    public static func += (lhs: inout MLTensor, rhs: MLTensor) { lhs = lhs + rhs }
}

extension MLTensor {
    public static func - (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _arith(lhs, _scalarTensor(rhs, like: lhs), -) }

    public static func - (lhs: some MLTensorScalar & Numeric, rhs: MLTensor) -> MLTensor { _arith(_scalarTensor(lhs, like: rhs), rhs, -) }

    public static func - (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _arith(lhs, rhs, -) }

    public static func -= (lhs: inout MLTensor, rhs: MLTensor) { lhs = lhs - rhs }
}

extension MLTensor {
    public static func * (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _arith(lhs, _scalarTensor(rhs, like: lhs), *) }

    public static func * (lhs: some MLTensorScalar & Numeric, rhs: MLTensor) -> MLTensor { _arith(_scalarTensor(lhs, like: rhs), rhs, *) }

    public static func * (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _arith(lhs, rhs, *) }

    public static func *= (lhs: inout MLTensor, rhs: MLTensor) { lhs = lhs * rhs }
}

extension MLTensor {
    public static func / (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _arith(lhs, _scalarTensor(rhs, like: lhs), /) }

    public static func / (lhs: some MLTensorScalar & Numeric, rhs: MLTensor) -> MLTensor { _arith(_scalarTensor(lhs, like: rhs), rhs, /) }

    public static func / (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _arith(lhs, rhs, /) }

    public static func /= (lhs: inout MLTensor, rhs: MLTensor) { lhs = lhs / rhs }
}

// resto com o sinal do divisor (x - floor(x / y) * y), como o operador mod do programa ML
@inline(__always) internal func _mlFloorMod(_ x: Double, _ y: Double) -> Double {
    if y == 0 { return .nan }
    let r = x - (x / y).rounded(.down) * y
    return r
}

extension MLTensor {
    public static func % (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _arith(lhs, _scalarTensor(rhs, like: lhs), _mlFloorMod) }

    public static func % (lhs: some MLTensorScalar & Numeric, rhs: MLTensor) -> MLTensor { _arith(_scalarTensor(lhs, like: rhs), rhs, _mlFloorMod) }

    @_disfavoredOverload public static func % (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _arith(lhs, rhs, _mlFloorMod) }

    public static func %= (lhs: inout MLTensor, rhs: MLTensor) { lhs = lhs % rhs }
}

extension MLTensor {
    public func pow(_ exponent: some MLTensorScalar & Numeric) -> MLTensor {
        let e = _mlScalarToDouble(exponent)
        return _map { _mlPow($0, e) }
    }

    @_disfavoredOverload public func pow(_ exponent: MLTensor) -> MLTensor { MLTensor._arith(self, exponent, _mlPow) }
}

public func pointwiseMin(_ lhs: MLTensor, _ rhs: MLTensor) -> MLTensor { MLTensor._arith(lhs, rhs) { Swift.min($0, $1) } }

public func pointwiseMin(_ lhs: MLTensor, _ rhs: some MLTensorScalar & Numeric) -> MLTensor {
    MLTensor._arith(lhs, MLTensor._scalarTensor(rhs, like: lhs)) { Swift.min($0, $1) }
}

public func pointwiseMin(_ lhs: some MLTensorScalar & Numeric, _ rhs: MLTensor) -> MLTensor {
    MLTensor._arith(MLTensor._scalarTensor(lhs, like: rhs), rhs) { Swift.min($0, $1) }
}

public func pointwiseMax(_ lhs: MLTensor, _ rhs: MLTensor) -> MLTensor { MLTensor._arith(lhs, rhs) { Swift.max($0, $1) } }

public func pointwiseMax(_ lhs: MLTensor, _ rhs: some MLTensorScalar & Numeric) -> MLTensor {
    MLTensor._arith(lhs, MLTensor._scalarTensor(rhs, like: lhs)) { Swift.max($0, $1) }
}

public func pointwiseMax(_ lhs: some MLTensorScalar & Numeric, _ rhs: MLTensor) -> MLTensor {
    MLTensor._arith(MLTensor._scalarTensor(lhs, like: rhs), rhs) { Swift.max($0, $1) }
}

extension MLTensor {
    public func tiled(multiples: [Int]) -> MLTensor {
        precondition(multiples.count == rank && multiples.allSatisfy { $0 >= 0 }, "MLTensor.tiled: \(multiples) não serve para o posto \(rank)")
        let outShape = zip(_shape, multiples).map { $0 * $1 }
        let st = _mlContiguousStrides(_shape)
        var r = [Double]()
        r.reserveCapacity(_mlScalarCount(outShape))
        let n = _mlScalarCount(outShape)
        let ost = _mlContiguousStrides(outShape)
        for i in 0..<n {
            var off = 0, rem = i
            for a in 0..<rank {
                let c = rem / ost[a]
                rem %= ost[a]
                off += (c % _shape[a]) * st[a]
            }
            r.append(_scalars[off])
        }
        return MLTensor(_shape: outShape, kind: _kind, scalars: r, normalized: true)
    }
}

extension MLTensor {
    public func bandPart(lowerBandCount: Int, upperBandCount: Int) -> MLTensor {
        precondition(rank >= 2, "MLTensor.bandPart: o tensor precisa de posto 2 ou mais")
        let m = _shape[rank - 2], n = _shape[rank - 1]
        var r = _scalars
        for i in 0..<r.count {
            let col = i % n, row = (i / n) % Swift.max(m, 1)
            let inLower = lowerBandCount < 0 || row - col <= lowerBandCount
            let inUpper = upperBandCount < 0 || col - row <= upperBandCount
            if !(inLower && inUpper) { r[i] = 0 }
        }
        return MLTensor(_shape: _shape, kind: _kind, scalars: r, normalized: true)
    }
}

extension MLTensor {
    internal func _scan(_ axis: Int, _ f: (Double, Double) -> Double) -> MLTensor {
        let ax = _ax(axis)
        let (outer, n, inner) = _split3(ax)
        var r = _scalars
        for o in 0..<outer {
            for i in 0..<inner {
                for k in 1..<Swift.max(n, 1) {
                    let j = (o * n + k) * inner + i
                    r[j] = _kind.normalize(f(r[j - inner], r[j]))
                }
            }
        }
        return MLTensor(_shape: _shape, kind: _kind, scalars: r, normalized: true)
    }

    public func cumulativeProduct(alongAxis axis: Int = 0) -> MLTensor { _scan(axis, *) }

    public func cumulativeSum(alongAxis axis: Int = 0) -> MLTensor { _scan(axis, +) }
}

extension MLTensor {
    internal func _sortedIndices(_ ax: Int, descending: Bool) -> [[Int]] {
        let (outer, n, inner) = _split3(ax)
        var all = [[Int]]()
        all.reserveCapacity(outer * inner)
        for o in 0..<outer {
            for i in 0..<inner {
                let vals = (0..<n).map { _scalars[(o * n + $0) * inner + i] }
                // ordenação estável; NaN vai para o fim
                let idx = (0..<n).sorted { a, b in
                    let x = vals[a], y = vals[b]
                    if x.isNaN || y.isNaN { return !x.isNaN && y.isNaN ? true : (x.isNaN == y.isNaN && a < b) }
                    if x == y { return a < b }
                    return descending ? x > y : x < y
                }
                all.append(idx)
            }
        }
        return all
    }

    public func topK(_ k: Int) -> (values: MLTensor, indices: MLTensor) {
        precondition(rank >= 1, "MLTensor.topK: o tensor precisa de posto 1 ou mais")
        let n = _shape[rank - 1]
        precondition(k >= 0 && k <= n, "MLTensor.topK: k = \(k) fora de 0...\(n)")
        let sorted = _sortedIndices(rank - 1, descending: true)
        var vals = [Double](), idx = [Double]()
        for (row, order) in sorted.enumerated() {
            for j in 0..<k {
                vals.append(_scalars[row * n + order[j]])
                idx.append(Double(order[j]))
            }
        }
        var sh = _shape
        sh[rank - 1] = k
        return (MLTensor(_shape: sh, kind: _kind, scalars: vals, normalized: true), MLTensor(_shape: sh, kind: .int32, scalars: idx))
    }
}

// ---------------------------------------------------------------- preenchimento

extension MLTensor {
    public enum PaddingMode: Hashable, Sendable {
        case constant(Float)
        case reflection
        case symmetric
    }
}

extension MLTensor.PaddingMode: CustomStringConvertible {
    public var description: String {
        switch self {
        case .constant(let v): return "constant(\(v))"
        case .reflection: return "reflection"
        case .symmetric: return "symmetric"
        }
    }
}

extension MLTensor {
    public func padded(forSizes sizes: [(before: Int, after: Int)], with value: Float) -> MLTensor {
        padded(forSizes: sizes, mode: .constant(value))
    }

    public func padded(forSizes sizes: [(before: Int, after: Int)], mode: MLTensor.PaddingMode) -> MLTensor {
        precondition(sizes.count == rank, "MLTensor.padded: \(sizes.count) pares para o posto \(rank)")
        let outShape = (0..<rank).map { _shape[$0] + sizes[$0].before + sizes[$0].after }
        let st = _mlContiguousStrides(_shape), ost = _mlContiguousStrides(outShape)
        let n = _mlScalarCount(outShape)
        var r = [Double]()
        r.reserveCapacity(n)
        func map(_ c: Int, _ len: Int) -> Int? {
            if c >= 0 && c < len { return c }
            switch mode {
            case .constant: return nil
            case .reflection:
                if len == 1 { return 0 }
                var x = c
                let period = 2 * (len - 1)
                x = ((x % period) + period) % period
                return x < len ? x : period - x
            case .symmetric:
                var x = c
                let period = 2 * len
                x = ((x % period) + period) % period
                return x < len ? x : period - 1 - x
            }
        }
        var fill = 0.0
        if case .constant(let v) = mode { fill = Double(v) }
        for i in 0..<n {
            var rem = i, off = 0, inside = true
            for a in 0..<rank {
                let c = rem / ost[a] - sizes[a].before
                rem %= ost[a]
                if let m = map(c, _shape[a]) { off += m * st[a] } else { inside = false }
            }
            r.append(inside && !_scalars.isEmpty ? _scalars[off] : fill)
        }
        return MLTensor(_shape: outShape, kind: _kind, scalars: r)
    }
}

extension MLTensor {
    public func argsort(alongAxis axis: Int = -1, descendingOrder: Bool = false) -> MLTensor {
        let ax = _ax(axis)
        let (outer, n, inner) = _split3(ax)
        let sorted = _sortedIndices(ax, descending: descendingOrder)
        var r = [Double](repeating: 0, count: scalarCount)
        for o in 0..<outer {
            for i in 0..<inner {
                let order = sorted[o * inner + i]
                for k in 0..<n { r[(o * n + k) * inner + i] = Double(order[k]) }
            }
        }
        return MLTensor(_shape: _shape, kind: .int32, scalars: r)
    }
}

// ---------------------------------------------------------------- comparações

extension MLTensor {
    internal static func _cmp(_ a: MLTensor, _ b: MLTensor, _ f: (Double, Double) -> Bool) -> MLTensor {
        _binary(a, b, kind: .bool) { f($0, $1) ? 1 : 0 }
    }

    public static func .== (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _cmp(lhs, _scalarTensor(rhs, like: lhs), ==) }

    public static func .== (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _cmp(lhs, rhs, ==) }
}

extension MLTensor {
    public static func .!= (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _cmp(lhs, _scalarTensor(rhs, like: lhs), !=) }

    public static func .!= (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _cmp(lhs, rhs, !=) }
}

extension MLTensor {
    public static func .> (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _cmp(lhs, _scalarTensor(rhs, like: lhs), >) }

    public static func .> (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _cmp(lhs, rhs, >) }
}

extension MLTensor {
    public static func .>= (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _cmp(lhs, _scalarTensor(rhs, like: lhs), >=) }

    public static func .>= (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _cmp(lhs, rhs, >=) }
}

extension MLTensor {
    public static func .< (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _cmp(lhs, _scalarTensor(rhs, like: lhs), <) }

    public static func .< (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _cmp(lhs, rhs, <) }
}

extension MLTensor {
    public static func .<= (lhs: MLTensor, rhs: some MLTensorScalar & Numeric) -> MLTensor { _cmp(lhs, _scalarTensor(rhs, like: lhs), <=) }

    public static func .<= (lhs: MLTensor, rhs: MLTensor) -> MLTensor { _cmp(lhs, rhs, <=) }
}

// ---------------------------------------------------------------- coleta e dispersão

extension MLTensor {
    internal func _index(_ v: Double, _ n: Int) -> Int {
        var i = Int(v)
        if i < 0 { i += n }
        precondition(i >= 0 && i < n, "MLTensor: índice \(Int(v)) fora de 0..<\(n)")
        return i
    }

    public func gathering(atIndices indices: MLTensor, alongAxis axis: Int) -> MLTensor {
        let ax = _ax(axis)
        let (outer, n, inner) = _split3(ax)
        let ix = indices._scalars.map { _index($0, n) }
        var r = [Double]()
        r.reserveCapacity(outer * ix.count * inner)
        for o in 0..<outer {
            for k in ix { r.append(contentsOf: _scalars[((o * n + k) * inner)..<((o * n + k + 1) * inner)]) }
        }
        let sh = Array(_shape[..<ax]) + indices._shape + Array(_shape[(ax + 1)...])
        return MLTensor(_shape: sh, kind: _kind, scalars: r, normalized: true)
    }
}

extension MLTensor {
    public func gathering(atIndices indices: MLTensor) -> MLTensor {
        precondition(indices.rank >= 1, "MLTensor.gathering: os índices precisam de posto 1 ou mais")
        let k = indices._shape[indices.rank - 1]
        precondition(k <= rank, "MLTensor.gathering: \(k) coordenadas para o posto \(rank)")
        let st = _mlContiguousStrides(_shape)
        let chunk = _shape[k...].reduce(1, *)
        let count = indices.scalarCount / Swift.max(k, 1)
        var r = [Double]()
        r.reserveCapacity(count * chunk)
        for q in 0..<count {
            var off = 0
            for a in 0..<k { off += _index(indices._scalars[q * k + a], _shape[a]) * st[a] }
            r.append(contentsOf: _scalars[off..<(off + chunk)])
        }
        let sh = Array(indices._shape.dropLast()) + Array(_shape[k...])
        return MLTensor(_shape: sh, kind: _kind, scalars: r, normalized: true)
    }
}

extension MLTensor {
    // dispersão ao longo de um eixo: para cada posição p dos índices, a saída em p (com p[eixo] = índices[p]) recebe o
    // valor de reposição da mesma posição
    internal func _scatter(_ indices: MLTensor, _ values: [Double], _ axis: Int) -> MLTensor {
        let ax = _ax(axis)
        precondition(indices.rank == rank, "MLTensor.replacing: os índices precisam do mesmo posto do tensor (\(rank))")
        let st = _mlContiguousStrides(_shape), ist = _mlContiguousStrides(indices._shape)
        var r = _scalars
        for q in 0..<indices.scalarCount {
            var rem = q, off = 0
            for a in 0..<rank {
                let c = rem / ist[a]
                rem %= ist[a]
                off += (a == ax ? _index(indices._scalars[q], _shape[a]) : c) * st[a]
            }
            r[off] = values[q]
        }
        return MLTensor(_shape: _shape, kind: _kind, scalars: r)
    }

    public func replacing(atIndices indices: MLTensor, with replacement: some MLTensorScalar, alongAxis axis: Int) -> MLTensor {
        _scatter(indices, [Double](repeating: _mlScalarToDouble(replacement), count: indices.scalarCount), axis)
    }

    public func replacing(with replacement: MLTensor, atIndices indices: MLTensor, alongAxis axis: Int) -> MLTensor {
        _scatter(indices, replacement._broadcasted(to: indices._shape), axis)
    }
}

// ---------------------------------------------------------------- recortes por intervalos

public struct _MLTensorRange: MLTensorRangeExpression {
    internal enum Kind: Sendable {
        case index(Int)
        case range(start: Int?, end: Int?, stride: Int)
        case fillAll
        case newAxis
        case squeezeAxis
    }

    internal let kind: Kind

    internal init(_ kind: Kind) { self.kind = kind }

    public var _mlTensorRange: _MLTensorRange { self }
}

public protocol MLTensorRangeExpression: Sendable {
    var _mlTensorRange: _MLTensorRange { get }
}

extension Int: MLTensorRangeExpression {
    public var _mlTensorRange: _MLTensorRange { _MLTensorRange(.index(self)) }
}

extension Range: MLTensorRangeExpression where Bound == Int {
    public var _mlTensorRange: _MLTensorRange { _MLTensorRange(.range(start: lowerBound, end: upperBound, stride: 1)) }
}

extension ClosedRange: MLTensorRangeExpression where Bound == Int {
    public var _mlTensorRange: _MLTensorRange { _MLTensorRange(.range(start: lowerBound, end: upperBound + 1, stride: 1)) }
}

extension PartialRangeFrom: MLTensorRangeExpression where Bound == Int {
    public var _mlTensorRange: _MLTensorRange { _MLTensorRange(.range(start: lowerBound, end: nil, stride: 1)) }
}

extension PartialRangeUpTo: MLTensorRangeExpression where Bound == Int {
    public var _mlTensorRange: _MLTensorRange { _MLTensorRange(.range(start: nil, end: upperBound, stride: 1)) }
}

extension PartialRangeThrough: MLTensorRangeExpression where Bound == Int {
    public var _mlTensorRange: _MLTensorRange { _MLTensorRange(.range(start: nil, end: upperBound + 1, stride: 1)) }
}

extension MLTensorRangeExpression where Self == _MLTensorRange {
    public static var fillAll: any MLTensorRangeExpression { _MLTensorRange(.fillAll) }

    public static var newAxis: any MLTensorRangeExpression { _MLTensorRange(.newAxis) }

    public static var squeezeAxis: any MLTensorRangeExpression { _MLTensorRange(.squeezeAxis) }

    public static func index(_ index: Int) -> any MLTensorRangeExpression { _MLTensorRange(.index(index)) }

    public static func range(_ range: Range<Int>, stride: Int = 1) -> any MLTensorRangeExpression {
        _MLTensorRange(.range(start: range.lowerBound, end: range.upperBound, stride: stride))
    }

    public static func closedRange(_ range: ClosedRange<Int>, stride: Int = 1) -> any MLTensorRangeExpression {
        _MLTensorRange(.range(start: range.lowerBound, end: range.upperBound + 1, stride: stride))
    }

    public static func partialRangeFrom(_ range: PartialRangeFrom<Int>, stride: Int = 1) -> any MLTensorRangeExpression {
        _MLTensorRange(.range(start: range.lowerBound, end: nil, stride: stride))
    }

    public static func partialRangeUpTo(_ range: PartialRangeUpTo<Int>, stride: Int = 1) -> any MLTensorRangeExpression {
        _MLTensorRange(.range(start: nil, end: range.upperBound, stride: stride))
    }

    public static func partialRangeUpTo(_ range: PartialRangeThrough<Int>, stride: Int = 1) -> any MLTensorRangeExpression {
        _MLTensorRange(.range(start: nil, end: range.upperBound + 1, stride: stride))
    }
}

extension MLTensor {
    // recorte com passos no formato do strided slice: máscaras de bits por posição da especificação
    @usableFromInline
    @frozen internal struct IndexPath {
        @usableFromInline
        internal let start: [Int], end: [Int], strides: [Int]
        @usableFromInline
        internal let beginMask: Int, endMask: Int, ellipsisMask: Int, newAxisMask: Int, squeezeAxisMask: Int

        @usableFromInline
        internal init(begin: [Int], end: [Int], strides: [Int], beginMask: Int, endMask: Int, ellipsisMask: Int, newAxisMask: Int, squeezeAxisMask: Int) {
            self.start = begin
            self.end = end
            self.strides = strides
            self.beginMask = beginMask
            self.endMask = endMask
            self.ellipsisMask = ellipsisMask
            self.newAxisMask = newAxisMask
            self.squeezeAxisMask = squeezeAxisMask
        }
    }

    internal static func _indexPath(_ specs: [_MLTensorRange.Kind]) -> IndexPath {
        var b = [Int](), e = [Int](), s = [Int]()
        var bm = 0, em = 0, el = 0, nm = 0, sm = 0
        for (i, k) in specs.enumerated() {
            let bit = 1 << i
            switch k {
            case .index(let x):
                b.append(x); e.append(x + 1); s.append(1); sm |= bit
            case .range(let st, let en, let step):
                b.append(st ?? 0); e.append(en ?? 0); s.append(step)
                if st == nil { bm |= bit }
                if en == nil { em |= bit }
            case .fillAll:
                b.append(0); e.append(0); s.append(1); el |= bit
            case .newAxis:
                b.append(0); e.append(0); s.append(1); nm |= bit
            case .squeezeAxis:
                b.append(0); e.append(1); s.append(1); sm |= bit
            }
        }
        return IndexPath(begin: b, end: e, strides: s, beginMask: bm, endMask: em, ellipsisMask: el, newAxisMask: nm, squeezeAxisMask: sm)
    }

    internal func _apply(_ p: IndexPath) -> MLTensor {
        let n = p.start.count
        // expande a reticência e aplica eixo a eixo
        let consumed = (0..<n).filter { p.ellipsisMask & (1 << $0) == 0 && p.newAxisMask & (1 << $0) == 0 }.count
        var axis = 0
        var outShape = [Int](), squeezeOut = [Bool]()
        var starts = [Int](), steps = [Int](), counts = [Int](), srcAxis = [Int]()
        func full(_ a: Int) {
            starts.append(0); steps.append(1); counts.append(_shape[a]); srcAxis.append(a)
            outShape.append(_shape[a]); squeezeOut.append(false)
        }
        for i in 0..<n {
            let bit = 1 << i
            if p.ellipsisMask & bit != 0 {
                let fill = rank - consumed
                for _ in 0..<Swift.max(fill, 0) { full(axis); axis += 1 }
                continue
            }
            if p.newAxisMask & bit != 0 {
                starts.append(0); steps.append(1); counts.append(1); srcAxis.append(-1)
                outShape.append(1); squeezeOut.append(false)
                continue
            }
            precondition(axis < rank, "MLTensor: mais intervalos que o posto \(rank)")
            let len = _shape[axis]
            let step = p.strides[i]
            precondition(step != 0, "MLTensor: passo zero num intervalo")
            if p.squeezeAxisMask & bit != 0 {
                var x = p.start[i]
                if x < 0 { x += len }
                precondition(x >= 0 && x < len, "MLTensor: índice \(p.start[i]) fora de 0..<\(len)")
                if p.end[i] == 1 && p.start[i] == 0 && len != 1 && p.strides[i] == 1 {
                    // squeezeAxis exige um eixo de tamanho 1
                    precondition(len == 1, "MLTensor: squeezeAxis num eixo de tamanho \(len)")
                }
                starts.append(x); steps.append(1); counts.append(1); srcAxis.append(axis)
                outShape.append(1); squeezeOut.append(true)
                axis += 1
                continue
            }
            func clampIndex(_ v: Int, _ isEnd: Bool) -> Int {
                var x = v < 0 ? v + len : v
                if step > 0 { x = Swift.min(Swift.max(x, 0), len) } else { x = Swift.min(Swift.max(x, -1), len - 1) }
                _ = isEnd
                return x
            }
            let st = p.beginMask & bit != 0 ? (step > 0 ? 0 : len - 1) : clampIndex(p.start[i], false)
            let en = p.endMask & bit != 0 ? (step > 0 ? len : -1) : clampIndex(p.end[i], true)
            let cnt = step > 0 ? Swift.max(0, (en - st + step - 1) / step) : Swift.max(0, (st - en - step - 1) / (-step))
            starts.append(st); steps.append(step); counts.append(cnt); srcAxis.append(axis)
            outShape.append(cnt); squeezeOut.append(false)
            axis += 1
        }
        while axis < rank { full(axis); axis += 1 }
        let inSt = _mlContiguousStrides(_shape)
        var base = 0
        var st = [Int]()
        for j in 0..<counts.count {
            if srcAxis[j] < 0 { st.append(0); continue }
            base += starts[j] * inSt[srcAxis[j]]
            st.append(steps[j] * inSt[srcAxis[j]])
        }
        var r = [Double]()
        r.reserveCapacity(_mlScalarCount(counts))
        let v = _scalars
        _mlForEachOffset(counts, st) { r.append(v[base + $0]) }
        let finalShape = zip(outShape, squeezeOut).filter { !$0.1 }.map { $0.0 }
        return MLTensor(_shape: finalShape, kind: _kind, scalars: r, normalized: true)
    }

    internal func _subscript(_ specs: [_MLTensorRange.Kind]) -> MLTensor { _apply(MLTensor._indexPath(specs)) }

    internal static func _spec(_ e: (any MLTensorRangeExpression)?) -> _MLTensorRange.Kind {
        e?._mlTensorRange.kind ?? .range(start: nil, end: nil, stride: 1)
    }

    internal static let _full: _MLTensorRange.Kind = .range(start: nil, end: nil, stride: 1)

    public subscript(firstRange: UnboundedRange, trailingRanges: (any MLTensorRangeExpression)?...) -> MLTensor {
        _subscript([MLTensor._full] + trailingRanges.map(MLTensor._spec))
    }

    public subscript(firstRange: (any MLTensorRangeExpression)?, secondRange: UnboundedRange, trailingRanges: (any MLTensorRangeExpression)?...) -> MLTensor {
        _subscript([MLTensor._spec(firstRange), MLTensor._full] + trailingRanges.map(MLTensor._spec))
    }

    public subscript(firstRange: (any MLTensorRangeExpression)?, secondRange: (any MLTensorRangeExpression)?, thirdRange: UnboundedRange, trailingRanges: (any MLTensorRangeExpression)?...) -> MLTensor {
        _subscript([MLTensor._spec(firstRange), MLTensor._spec(secondRange), MLTensor._full] + trailingRanges.map(MLTensor._spec))
    }

    public subscript(firstRange: (any MLTensorRangeExpression)?, secondRange: (any MLTensorRangeExpression)?, thirdRange: (any MLTensorRangeExpression)?, fourthRange: UnboundedRange, trailingRanges: (any MLTensorRangeExpression)?...) -> MLTensor {
        _subscript([MLTensor._spec(firstRange), MLTensor._spec(secondRange), MLTensor._spec(thirdRange), MLTensor._full] + trailingRanges.map(MLTensor._spec))
    }

    public subscript(ranges: (any MLTensorRangeExpression)?...) -> MLTensor {
        _subscript(ranges.map(MLTensor._spec))
    }
}

// ---------------------------------------------------------------- reduções

extension MLTensor {
    public func sum(keepRank: Bool = false) -> MLTensor { _reduce(nil, keepRank: keepRank, initial: 0, +) }

    public func sum(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { sum(alongAxes: axes, keepRank: keepRank) }

    public func sum(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor { _reduce(axes, keepRank: keepRank, initial: 0, +) }
}

extension MLTensor {
    public func mean(keepRank: Bool = false) -> MLTensor { _reduce(nil, keepRank: keepRank, initial: 0, +) { $0 / Double($1) } }

    public func mean(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { mean(alongAxes: axes, keepRank: keepRank) }

    public func mean(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor { _reduce(axes, keepRank: keepRank, initial: 0, +) { $0 / Double($1) } }
}

extension MLTensor {
    public func min(keepRank: Bool = false) -> MLTensor { _reduce(nil, keepRank: keepRank, initial: .infinity) { Swift.min($0, $1) } }

    public func min(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { min(alongAxes: axes, keepRank: keepRank) }

    public func min(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor { _reduce(axes, keepRank: keepRank, initial: .infinity) { Swift.min($0, $1) } }
}

extension MLTensor {
    public func max(keepRank: Bool = false) -> MLTensor { _reduce(nil, keepRank: keepRank, initial: -.infinity) { Swift.max($0, $1) } }

    public func max(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { max(alongAxes: axes, keepRank: keepRank) }

    public func max(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor { _reduce(axes, keepRank: keepRank, initial: -.infinity) { Swift.max($0, $1) } }
}

extension MLTensor {
    public func product(keepRank: Bool = false) -> MLTensor { _reduce(nil, keepRank: keepRank, initial: 1, *) }

    public func product(alongAxes axes: Int..., keepRank: Bool = false) -> MLTensor { product(alongAxes: axes, keepRank: keepRank) }

    public func product(alongAxes axes: [Int], keepRank: Bool = false) -> MLTensor { _reduce(axes, keepRank: keepRank, initial: 1, *) }
}

extension MLTensor {
    public func argmax() -> MLTensor { _argReduce(nil, keepRank: false, better: >) }

    public func argmax(alongAxis axis: Int, keepRank: Bool = false) -> MLTensor { _argReduce(axis, keepRank: keepRank, better: >) }
}

extension MLTensor {
    public func argmin() -> MLTensor { _argReduce(nil, keepRank: false, better: <) }

    public func argmin(alongAxis axis: Int, keepRank: Bool = false) -> MLTensor { _argReduce(axis, keepRank: keepRank, better: <) }
}

// ---------------------------------------------------------------- funções elemento a elemento

extension MLTensor {
    prefix public static func - (rhs: MLTensor) -> MLTensor { rhs._map { -$0 } }
}

extension MLTensor {
    public func abs() -> MLTensor { _map { Swift.abs($0) } }
    public func acos() -> MLTensor { _map { Darwin.acos($0) } }
    public func acosh() -> MLTensor { _map { Darwin.acosh($0) } }
    public func asin() -> MLTensor { _map { Darwin.asin($0) } }
    public func asinh() -> MLTensor { _map { Darwin.asinh($0) } }
    public func atan() -> MLTensor { _map { Darwin.atan($0) } }
    public func atanh() -> MLTensor { _map { Darwin.atanh($0) } }
    public func ceil() -> MLTensor { _map { $0.rounded(.up) } }
    public func cos() -> MLTensor { _map { Darwin.cos($0) } }
    public func cosh() -> MLTensor { _map { Darwin.cosh($0) } }
    public func exp() -> MLTensor { _map { _mlExp($0) } }
    public func exp2() -> MLTensor { _map { Darwin.exp2($0) } }
    public func floor() -> MLTensor { _map { $0.rounded(.down) } }
    public func log() -> MLTensor { _map { _mlLog($0) } }
    public func reciprocal() -> MLTensor { _map { 1 / $0 } }
    public func round() -> MLTensor { _map { $0.rounded(.toNearestOrEven) } }
    public func rsqrt() -> MLTensor { _map { 1 / _mlSqrt($0) } }
    public func sign() -> MLTensor { _map { $0 > 0 ? 1 : ($0 < 0 ? -1 : 0) } }
    public func sin() -> MLTensor { _map { Darwin.sin($0) } }
    public func sinh() -> MLTensor { _map { Darwin.sinh($0) } }
    public func squareRoot() -> MLTensor { _map { _mlSqrt($0) } }
    public func squared() -> MLTensor { _map { $0 * $0 } }
    public func tan() -> MLTensor { _map { Darwin.tan($0) } }
    public func tanh() -> MLTensor { _map { Darwin.tanh($0) } }
}

// ---------------------------------------------------------------- aleatórios

// gerador com semente (SplitMix64): a mesma semente dá a mesma sequência
internal struct _MLSeededGenerator: RandomNumberGenerator {
    var state: UInt64
    mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

internal func _mlRandomValues(_ n: Int, seed: UInt64?, _ f: (inout any RandomNumberGenerator) -> Double) -> [Double] {
    var g: any RandomNumberGenerator = seed.map { _MLSeededGenerator(state: $0) } ?? SystemRandomNumberGenerator()
    return (0..<n).map { _ in f(&g) }
}

internal func _mlUnit(_ g: inout any RandomNumberGenerator) -> Double {
    Double(g.next() >> 11) * (1.0 / 9007199254740992.0)
}

extension MLTensor {
    public init<Scalar>(randomNormal shape: [Int], mean: Scalar = Scalar.init(0.0), standardDeviation: Scalar = Scalar.init(1.0), seed: UInt64? = nil, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: BinaryFloatingPoint {
        let m = Double(mean), sd = Double(standardDeviation)
        let vals = _mlRandomValues(_mlScalarCount(shape), seed: seed) { g in
            // Box-Muller
            let u1 = Swift.max(_mlUnit(&g), Double.leastNonzeroMagnitude), u2 = _mlUnit(&g)
            return m + sd * (-2 * _mlLog(u1)).squareRoot() * Darwin.cos(2 * Double.pi * u2)
        }
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: vals)
    }
}

extension MLTensor {
    public init<Scalar>(randomUniform shape: [Int], in bounds: Range<Scalar> = 0..<1, seed: UInt64? = nil, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: BinaryFloatingPoint {
        let lo = Double(bounds.lowerBound), hi = Double(bounds.upperBound)
        let kind = _MLTensorKind(scalarType)
        let vals = _mlRandomValues(_mlScalarCount(shape), seed: seed) { g in
            let v = kind.normalize(lo + (hi - lo) * _mlUnit(&g))
            return v < hi ? v : lo
        }
        self.init(_shape: shape, kind: kind, scalars: vals)
    }
}

extension MLTensor {
    public init<Scalar>(randomUniform shape: [Int], in bounds: ClosedRange<Scalar> = 0...1, seed: UInt64? = nil, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: BinaryInteger {
        let lo = Double(bounds.lowerBound), hi = Double(bounds.upperBound)
        let span = UInt64(hi - lo) &+ 1
        let vals = _mlRandomValues(_mlScalarCount(shape), seed: seed) { g in
            lo + Double(span == 0 ? g.next() : g.next() % span)
        }
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: vals)
    }
}

// ---------------------------------------------------------------- produto de matrizes

extension MLTensor {
    public func matmul(_ other: MLTensor) -> MLTensor {
        precondition(rank >= 1 && other.rank >= 1, "MLTensor.matmul: os tensores precisam de posto 1 ou mais")
        let a = rank == 1 ? expandingShape(at: [0]) : self
        let b = other.rank == 1 ? other.expandingShape(at: [1]) : other
        let m = a._shape[a.rank - 2], k = a._shape[a.rank - 1]
        let k2 = b._shape[b.rank - 2], n = b._shape[b.rank - 1]
        precondition(k == k2, "MLTensor.matmul: formas \(_shape) e \(other._shape) incompatíveis")
        let batch = _mlBroadcastShape(Array(a._shape.dropLast(2)), Array(b._shape.dropLast(2)))
        let av = a._broadcasted(to: batch + [m, k]), bv = b._broadcasted(to: batch + [k, n])
        let nb = _mlScalarCount(batch)
        var r = [Double](repeating: 0, count: nb * m * n)
        for q in 0..<nb {
            let ao = q * m * k, bo = q * k * n, ro = q * m * n
            for i in 0..<m {
                for p in 0..<k {
                    let x = av[ao + i * k + p]
                    if x == 0 { continue }
                    for j in 0..<n { r[ro + i * n + j] += x * bv[bo + p * n + j] }
                }
            }
        }
        var sh = batch + [m, n]
        if other.rank == 1 { sh.removeLast() }
        if rank == 1 { sh.remove(at: sh.count - (other.rank == 1 ? 1 : 2)) }
        return MLTensor(_shape: sh, kind: .common(_kind, other._kind), scalars: r)
    }
}

// ---------------------------------------------------------------- política de cálculo

public struct MLComputePolicy: Sendable, Hashable, CustomStringConvertible {
    internal let _computeUnits: MLComputeUnits

    internal init(_units: MLComputeUnits) { _computeUnits = _units }

    public static func == (a: MLComputePolicy, b: MLComputePolicy) -> Bool { a._computeUnits == b._computeUnits }

    public func hash(into hasher: inout Hasher) { hasher.combine(_computeUnits.rawValue) }
}

extension MLComputePolicy {
    public var description: String {
        switch _computeUnits {
        case .cpuOnly: return "MLComputePolicy(computeUnits: .cpuOnly)"
        case .cpuAndGPU: return "MLComputePolicy(computeUnits: .cpuAndGPU)"
        case .cpuAndNeuralEngine: return "MLComputePolicy(computeUnits: .cpuAndNeuralEngine)"
        case .all: return "MLComputePolicy(computeUnits: .all)"
        @unknown default: return "MLComputePolicy(computeUnits: \(_computeUnits.rawValue))"
        }
    }
}

extension MLComputePolicy: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["computeUnits": _computeUnits], displayStyle: .struct) }
}

extension MLComputePolicy {
    public static var cpuAndGPU: MLComputePolicy { MLComputePolicy(_units: .cpuAndGPU) }

    public static var cpuOnly: MLComputePolicy { MLComputePolicy(_units: .cpuOnly) }

    public init(_ computeUnits: MLComputeUnits) { self.init(_units: computeUnits) }
}

internal enum _MLTensorComputePolicy {
    // valor local da tarefa (sem a macro @TaskLocal, que precisa do plugin do compilador)
    internal static let current = TaskLocal<MLComputePolicy>(wrappedValue: .cpuAndGPU)
}

public func withMLTensorComputePolicy<Result>(_ computePolicy: MLComputePolicy, _ body: () throws -> Result) rethrows -> Result {
    try _MLTensorComputePolicy.current.withValue(computePolicy) { try body() }
}

public func withMLTensorComputePolicy<R>(_ computePolicy: MLComputePolicy, _ body: () async throws -> R) async rethrows -> R {
    try await _MLTensorComputePolicy.current.withValue(computePolicy) { try await body() }
}

// ---------------------------------------------------------------- criação

extension MLTensor {
    public init(unsafeUninitializedShape shape: [Int], scalarType: any MLTensorScalar.Type, initializingWith initializer: (UnsafeMutableRawBufferPointer) throws -> Void) rethrows {
        let kind = _MLTensorKind(scalarType)
        let n = _mlScalarCount(shape)
        let raw = UnsafeMutableRawBufferPointer.allocate(byteCount: Swift.max(n * kind.byteSize, 1), alignment: 16)
        defer { raw.deallocate() }
        raw.initializeMemory(as: UInt8.self, repeating: 0)
        try initializer(UnsafeMutableRawBufferPointer(rebasing: raw[0..<(n * kind.byteSize)]))
        let base = UnsafeRawPointer(raw.baseAddress!)
        self.init(_shape: shape, kind: kind, scalars: (0..<n).map { kind.load(base + $0 * kind.byteSize) }, normalized: true)
    }
}

extension MLTensor {
    public init(shape: [Int], scalars: some Collection<Float>) {
        self.init(_shape: shape, kind: .float, scalars: scalars.map { Double($0) }, normalized: true)
    }

    public init<Scalar>(shape: [Int], scalars: some Collection<Scalar>, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar {
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: scalars.map { _mlScalarToDouble($0) })
    }

    public init<Scalar>(_ value: Scalar, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar {
        self.init(_shape: [], kind: _MLTensorKind(scalarType), scalars: [_mlScalarToDouble(value)])
    }

    public init<Scalar>(_ scalars: some Collection<Scalar>, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar {
        self.init(_shape: [scalars.count], kind: _MLTensorKind(scalarType), scalars: scalars.map { _mlScalarToDouble($0) })
    }

    public init(_ scalars: some Collection<Float>) {
        self.init(_shape: [scalars.count], kind: .float, scalars: scalars.map { Double($0) }, normalized: true)
    }

    public init(_ scalars: some Collection<Int32>) {
        self.init(_shape: [scalars.count], kind: .int32, scalars: scalars.map { Double($0) }, normalized: true)
    }
}

extension MLTensor {
    public init(repeating repeatedValue: Float, shape: [Int]) {
        self.init(_shape: shape, kind: .float, scalars: [Double](repeating: Double(repeatedValue), count: _mlScalarCount(shape)), normalized: true)
    }

    public init<Scalar>(repeating repeatedValue: Scalar, shape: [Int], scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar {
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: [Double](repeating: _mlScalarToDouble(repeatedValue), count: _mlScalarCount(shape)))
    }

    public init<Scalar>(zeros shape: [Int], scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: FixedWidthInteger {
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: [Double](repeating: 0, count: _mlScalarCount(shape)), normalized: true)
    }

    public init<Scalar>(zeros shape: [Int], scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: BinaryFloatingPoint, Scalar.RawSignificand: FixedWidthInteger {
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: [Double](repeating: 0, count: _mlScalarCount(shape)), normalized: true)
    }

    public init<Scalar>(ones shape: [Int], scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: FixedWidthInteger {
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: [Double](repeating: 1, count: _mlScalarCount(shape)), normalized: true)
    }

    public init<Scalar>(ones shape: [Int], scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: BinaryFloatingPoint, Scalar.RawSignificand: FixedWidthInteger {
        self.init(_shape: shape, kind: _MLTensorKind(scalarType), scalars: [Double](repeating: 1, count: _mlScalarCount(shape)), normalized: true)
    }
}

extension MLTensor {
    @inlinable public init(rangeFrom start: Float, to end: Float, by stride: Float.Stride) {
        self.init(rangeFrom: start, to: end, by: stride, scalarType: Float.self)
    }

    @inlinable public init<Scalar>(rangeFrom start: Scalar, to end: Scalar, by stride: Scalar.Stride, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: Strideable {
        self.init(
            Array<Scalar>(Swift.stride(from: start, to: end, by: stride)),
            scalarType: scalarType
        )
    }

    public init(linearSpaceFrom start: Float, through end: Float, count: Int) {
        self.init(linearSpaceFrom: start, through: end, count: count, scalarType: Float.self)
    }

    public init<Scalar>(linearSpaceFrom start: Scalar, through end: Scalar, count: Int, scalarType: Scalar.Type = Scalar.self) where Scalar: MLTensorScalar, Scalar: BinaryFloatingPoint {
        precondition(count >= 0, "MLTensor(linearSpaceFrom:): contagem negativa")
        let a = Double(start), b = Double(end)
        let vals = (0..<count).map { i in count == 1 ? a : a + (b - a) * Double(i) / Double(count - 1) }
        self.init(_shape: [count], kind: _MLTensorKind(scalarType), scalars: vals)
    }
}

extension MLTensor: ExpressibleByFloatLiteral {
    public typealias FloatLiteralType = Float

    public init(floatLiteral: Float) {
        self.init(_shape: [], kind: .float, scalars: [Double(floatLiteral)], normalized: true)
    }
}

extension MLTensor: ExpressibleByIntegerLiteral {
    public typealias IntegerLiteralType = Int32

    public init(integerLiteral: Int32) {
        self.init(_shape: [], kind: .int32, scalars: [Double(integerLiteral)], normalized: true)
    }
}

extension MLTensor: ExpressibleByBooleanLiteral {
    public typealias BooleanLiteralType = Bool

    public init(booleanLiteral: Bool) {
        self.init(_shape: [], kind: .bool, scalars: [booleanLiteral ? 1 : 0], normalized: true)
    }
}

extension MLTensor {
    public init<ShapedArray>(_ shapedArray: ShapedArray) where ShapedArray: MLShapedArrayProtocol, ShapedArray.Scalar: MLTensorScalar {
        self.init(_shape: shapedArray.shape, kind: _MLTensorKind(ShapedArray.Scalar.self),
                  scalars: shapedArray._view.scalars.map { _mlScalarToDouble($0) })
    }
}

extension MLTensor {
    public init(shape: [Int], data: Data, scalarType: any MLTensorScalar.Type) {
        let kind = _MLTensorKind(scalarType)
        let n = _mlScalarCount(shape)
        precondition(data.count >= n * kind.byteSize, "MLTensor(shape:data:): o Data tem \(data.count) bytes, a forma pede \(n * kind.byteSize)")
        let vals: [Double] = data.withUnsafeBytes { raw in (0..<n).map { kind.load(raw.baseAddress! + $0 * kind.byteSize) } }
        self.init(_shape: shape, kind: kind, scalars: vals, normalized: true)
    }

    public init(bytesNoCopy bytes: UnsafeRawBufferPointer, shape: [Int], scalarType: any MLTensorScalar.Type, deallocator: Data.Deallocator) {
        let kind = _MLTensorKind(scalarType)
        let n = _mlScalarCount(shape)
        precondition(bytes.count >= n * kind.byteSize, "MLTensor(bytesNoCopy:): o buffer tem \(bytes.count) bytes, a forma pede \(n * kind.byteSize)")
        let base = bytes.baseAddress
        let vals: [Double] = (0..<n).map { kind.load(base! + $0 * kind.byteSize) }
        self.init(_shape: shape, kind: kind, scalars: vals, normalized: true)
        // os valores foram lidos: o buffer volta ao dono pelo deallocator (o Data sem cópia o chama ao morrer)
        if let p = base {
            _ = Data(bytesNoCopy: UnsafeMutableRawPointer(mutating: p), count: Swift.max(bytes.count, 1), deallocator: deallocator)
        }
    }
}

extension MLTensor {
    public func shapedArray<Scalar>(of scalarType: Scalar.Type) async -> MLShapedArray<Scalar> where Scalar: MLShapedArrayScalar, Scalar: MLTensorScalar {
        MLShapedArray<Scalar>(scalars: _scalars.map { _mlScalarFromDouble($0, as: Scalar.self) }, shape: _shape)
    }
}
