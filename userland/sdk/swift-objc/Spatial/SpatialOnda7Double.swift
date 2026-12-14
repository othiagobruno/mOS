// mOS — overlay Swift do Spatial (onda 7): os tipos de precisão dupla. Este arquivo é a fonte do
// SpatialOnda7Float.swift (tools: troca os nomes dos tipos por *Float, Double por Float e simd_double* por
// simd_float*); por isso não há nada aqui que misture as duas precisões.
//
// Convenções: Vector3D.forward é +z, up é +y, right é +x. A transformação afim guarda a matriz 4x3 por colunas (as três
// primeiras são a parte linear, a quarta a translação); a projetiva é a matriz 4x4 que multiplica (x, y, z, 1) pela
// direita. A rotação é o quatérnio unitário (ix, iy, iz, r).
import Darwin
import simd

// MARK: - aritmética interna

extension Vector3D {
    @usableFromInline
    internal static func _cross(_ a: SIMD3<Double>, _ b: SIMD3<Double>) -> SIMD3<Double> {
        return SIMD3<Double>(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x)
    }

    @usableFromInline
    internal static func _dot(_ a: SIMD3<Double>, _ b: SIMD3<Double>) -> Double {
        return (a * b).sum()
    }

    @usableFromInline
    internal static func _length(_ a: SIMD3<Double>) -> Double {
        return _dot(a, a).squareRoot()
    }

    @usableFromInline
    internal static func _normalize(_ a: SIMD3<Double>) -> SIMD3<Double> {
        let l = _length(a)
        return l > 0 ? a / l : a
    }

    @usableFromInline
    internal static func _isFinite(_ a: SIMD3<Double>) -> Bool {
        return a.x.isFinite && a.y.isFinite && a.z.isFinite
    }

    @usableFromInline
    internal static func _isNaN(_ a: SIMD3<Double>) -> Bool {
        return a.x.isNaN || a.y.isNaN || a.z.isNaN
    }

    @usableFromInline
    internal static func _approx(_ a: SIMD3<Double>, _ b: SIMD3<Double>, _ tol: Double) -> Bool {
        let d = a - b
        return abs(d.x) <= tol && abs(d.y) <= tol && abs(d.z) <= tol
    }

    // cisalhamento de um vetor: o eixo escolhido soma os fatores vezes a própria coordenada às outras duas
    @usableFromInline
    internal static func _shearVector(_ v: SIMD3<Double>, _ shear: AxisWithFactors) -> SIMD3<Double> {
        switch shear {
        case .xAxis(let fy, let fz):
            return SIMD3<Double>(v.x, v.y + Double(fy) * v.x, v.z + Double(fz) * v.x)
        case .yAxis(let fx, let fz):
            return SIMD3<Double>(v.x + Double(fx) * v.y, v.y, v.z + Double(fz) * v.y)
        case .zAxis(let fx, let fy):
            return SIMD3<Double>(v.x + Double(fx) * v.z, v.y + Double(fy) * v.z, v.z)
        }
    }
}

extension Rotation3D {
    @usableFromInline
    internal static func _mul(_ a: SIMD4<Double>, _ b: SIMD4<Double>) -> SIMD4<Double> {
        let av = SIMD3<Double>(a.x, a.y, a.z)
        let bv = SIMD3<Double>(b.x, b.y, b.z)
        let w = a.w * b.w - Vector3D._dot(av, bv)
        let v = a.w * bv + b.w * av + Vector3D._cross(av, bv)
        return SIMD4<Double>(v.x, v.y, v.z, w)
    }

    @usableFromInline
    internal static func _conjugate(_ q: SIMD4<Double>) -> SIMD4<Double> {
        return SIMD4<Double>(-q.x, -q.y, -q.z, q.w)
    }

    @usableFromInline
    internal static func _inverse(_ q: SIMD4<Double>) -> SIMD4<Double> {
        let n = (q * q).sum()
        return n > 0 ? _conjugate(q) / n : q
    }

    @usableFromInline
    internal static func _normalize(_ q: SIMD4<Double>) -> SIMD4<Double> {
        let n = (q * q).sum().squareRoot()
        return n > 0 ? q / n : q
    }

    // q v q* para um quatérnio unitário
    @usableFromInline
    internal static func _act(_ q: SIMD4<Double>, _ v: SIMD3<Double>) -> SIMD3<Double> {
        let u = SIMD3<Double>(q.x, q.y, q.z)
        let t = 2 * Vector3D._cross(u, v)
        return v + q.w * t + Vector3D._cross(u, t)
    }

    @usableFromInline
    internal static func _axisAngle(_ axis: SIMD3<Double>, _ angle: Double) -> SIMD4<Double> {
        let n = Vector3D._normalize(axis)
        let s = Darwin.sin(angle / 2)
        return SIMD4<Double>(n.x * s, n.y * s, n.z * s, Darwin.cos(angle / 2))
    }

    // as colunas de uma matriz de rotação (ortonormal) para o quatérnio
    @usableFromInline
    internal static func _fromMatrix(_ c0: SIMD3<Double>, _ c1: SIMD3<Double>, _ c2: SIMD3<Double>) -> SIMD4<Double> {
        let m00 = c0.x, m10 = c0.y, m20 = c0.z
        let m01 = c1.x, m11 = c1.y, m21 = c1.z
        let m02 = c2.x, m12 = c2.y, m22 = c2.z
        let tr = m00 + m11 + m22
        var q: SIMD4<Double>
        if tr > 0 {
            let s = (tr + 1).squareRoot() * 2
            q = SIMD4<Double>((m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, s / 4)
        } else if m00 > m11 && m00 > m22 {
            let s = (1 + m00 - m11 - m22).squareRoot() * 2
            q = SIMD4<Double>(s / 4, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s)
        } else if m11 > m22 {
            let s = (1 + m11 - m00 - m22).squareRoot() * 2
            q = SIMD4<Double>((m01 + m10) / s, s / 4, (m12 + m21) / s, (m02 - m20) / s)
        } else {
            let s = (1 + m22 - m00 - m11).squareRoot() * 2
            q = SIMD4<Double>((m02 + m20) / s, (m12 + m21) / s, s / 4, (m10 - m01) / s)
        }
        return _normalize(q)
    }

    @usableFromInline
    internal static func _columns(_ q: SIMD4<Double>) -> (SIMD3<Double>, SIMD3<Double>, SIMD3<Double>) {
        return (_act(q, SIMD3<Double>(1, 0, 0)), _act(q, SIMD3<Double>(0, 1, 0)), _act(q, SIMD3<Double>(0, 0, 1)))
    }

    // rotação que leva +z a forward e deixa +y o mais perto possível de up
    @usableFromInline
    internal static func _lookRotation(_ forward: SIMD3<Double>, _ up: SIMD3<Double>) -> SIMD4<Double> {
        let f = Vector3D._normalize(forward)
        var r = Vector3D._cross(up, f)
        if Vector3D._length(r) < 1e-12 {
            // up paralelo a forward: qualquer perpendicular serve
            let alt = abs(f.x) < 0.9 ? SIMD3<Double>(1, 0, 0) : SIMD3<Double>(0, 0, 1)
            r = Vector3D._cross(Vector3D._cross(f, alt), f)
        }
        r = Vector3D._normalize(r)
        let u = Vector3D._cross(f, r)
        return _fromMatrix(r, u, f)
    }

    // a menor rotação que leva a direção a até a direção b
    @usableFromInline
    internal static func _between(_ a: SIMD3<Double>, _ b: SIMD3<Double>) -> SIMD4<Double> {
        let na = Vector3D._normalize(a)
        let nb = Vector3D._normalize(b)
        let d = Vector3D._dot(na, nb)
        if d < -1 + 1e-12 {
            var axis = Vector3D._cross(SIMD3<Double>(1, 0, 0), na)
            if Vector3D._length(axis) < 1e-12 {
                axis = Vector3D._cross(SIMD3<Double>(0, 1, 0), na)
            }
            return _axisAngle(axis, Double.pi)
        }
        let c = Vector3D._cross(na, nb)
        return _normalize(SIMD4<Double>(c.x, c.y, c.z, 1 + d))
    }
}

extension ProjectiveTransform3D {
    @usableFromInline
    internal static var _identityMatrix: simd_double4x4 {
        return simd_double4x4(columns: (SIMD4<Double>(1, 0, 0, 0), SIMD4<Double>(0, 1, 0, 0),
                                        SIMD4<Double>(0, 0, 1, 0), SIMD4<Double>(0, 0, 0, 1)))
    }

    @usableFromInline
    internal static func _mulMV(_ m: simd_double4x4, _ v: SIMD4<Double>) -> SIMD4<Double> {
        return m.columns.0 * v.x + m.columns.1 * v.y + m.columns.2 * v.z + m.columns.3 * v.w
    }

    @usableFromInline
    internal static func _mulMM(_ a: simd_double4x4, _ b: simd_double4x4) -> simd_double4x4 {
        return simd_double4x4(columns: (_mulMV(a, b.columns.0), _mulMV(a, b.columns.1),
                                        _mulMV(a, b.columns.2), _mulMV(a, b.columns.3)))
    }

    @usableFromInline
    internal static func _column(_ m: simd_double4x4, _ i: Int) -> SIMD4<Double> {
        switch i {
        case 0: return m.columns.0
        case 1: return m.columns.1
        case 2: return m.columns.2
        default: return m.columns.3
        }
    }

    // eliminação de Gauss-Jordan com pivô parcial; nil para matriz singular
    @usableFromInline
    internal static func _inverse(_ m: simd_double4x4) -> simd_double4x4? {
        var a = [[Double]](repeating: [Double](repeating: 0, count: 8), count: 4)
        for c in 0..<4 {
            let col = _column(m, c)
            for r in 0..<4 {
                a[r][c] = col[r]
            }
        }
        for r in 0..<4 {
            a[r][4 + r] = 1
        }
        for c in 0..<4 {
            var p = c
            for r in (c + 1)..<4 where abs(a[r][c]) > abs(a[p][c]) {
                p = r
            }
            if a[p][c] == 0 || !a[p][c].isFinite {
                return nil
            }
            if p != c {
                a.swapAt(p, c)
            }
            let piv = a[c][c]
            for k in 0..<8 {
                a[c][k] /= piv
            }
            for r in 0..<4 where r != c {
                let f = a[r][c]
                if f != 0 {
                    for k in 0..<8 {
                        a[r][k] -= f * a[c][k]
                    }
                }
            }
        }
        var cols = [SIMD4<Double>](repeating: SIMD4<Double>(), count: 4)
        for c in 0..<4 {
            cols[c] = SIMD4<Double>(a[0][4 + c], a[1][4 + c], a[2][4 + c], a[3][4 + c])
        }
        return simd_double4x4(columns: (cols[0], cols[1], cols[2], cols[3]))
    }

    @usableFromInline
    internal static func _approx(_ a: simd_double4x4, _ b: simd_double4x4, _ tol: Double) -> Bool {
        for i in 0..<4 {
            let d = _column(a, i) - _column(b, i)
            if abs(d.x) > tol || abs(d.y) > tol || abs(d.z) > tol || abs(d.w) > tol {
                return false
            }
        }
        return true
    }

    @usableFromInline
    internal static func _from(scale s: SIMD3<Double>, rotation q: SIMD4<Double>, translation t: SIMD3<Double>) -> simd_double4x4 {
        let (r0, r1, r2) = Rotation3D._columns(q)
        let c0 = r0 * s.x, c1 = r1 * s.y, c2 = r2 * s.z
        return simd_double4x4(columns: (SIMD4<Double>(c0.x, c0.y, c0.z, 0), SIMD4<Double>(c1.x, c1.y, c1.z, 0),
                                        SIMD4<Double>(c2.x, c2.y, c2.z, 0), SIMD4<Double>(t.x, t.y, t.z, 1)))
    }

    @usableFromInline
    internal static func _shearMatrix(_ shear: AxisWithFactors) -> simd_double4x4 {
        let e0 = Vector3D._shearVector(SIMD3<Double>(1, 0, 0), shear)
        let e1 = Vector3D._shearVector(SIMD3<Double>(0, 1, 0), shear)
        let e2 = Vector3D._shearVector(SIMD3<Double>(0, 0, 1), shear)
        return simd_double4x4(columns: (SIMD4<Double>(e0.x, e0.y, e0.z, 0), SIMD4<Double>(e1.x, e1.y, e1.z, 0),
                                        SIMD4<Double>(e2.x, e2.y, e2.z, 0), SIMD4<Double>(0, 0, 0, 1)))
    }

    @usableFromInline
    internal static func _flipMatrix(_ axis: Axis3D) -> simd_double4x4 {
        let sx: Double = axis.rawValue & 1 != 0 ? -1 : 1
        let sy: Double = axis.rawValue & 2 != 0 ? -1 : 1
        let sz: Double = axis.rawValue & 4 != 0 ? -1 : 1
        return simd_double4x4(columns: (SIMD4<Double>(sx, 0, 0, 0), SIMD4<Double>(0, sy, 0, 0),
                                        SIMD4<Double>(0, 0, sz, 0), SIMD4<Double>(0, 0, 0, 1)))
    }

    // aplica a um ponto (com a divisão perspectiva) e a um vetor (sem a translação)
    @usableFromInline
    internal static func _point(_ m: simd_double4x4, _ p: SIMD3<Double>) -> SIMD3<Double> {
        let r = _mulMV(m, SIMD4<Double>(p.x, p.y, p.z, 1))
        let w = r.w == 0 ? 1 : r.w
        return SIMD3<Double>(r.x, r.y, r.z) / w
    }

    @usableFromInline
    internal static func _vector(_ m: simd_double4x4, _ v: SIMD3<Double>) -> SIMD3<Double> {
        let r = _mulMV(m, SIMD4<Double>(v.x, v.y, v.z, 0))
        return SIMD3<Double>(r.x, r.y, r.z)
    }

    // caixa envolvente dos oito cantos de (origem, tamanho) depois da matriz
    @usableFromInline
    internal static func _box(_ m: simd_double4x4, _ o: SIMD3<Double>, _ s: SIMD3<Double>) -> (SIMD3<Double>, SIMD3<Double>) {
        var lo = SIMD3<Double>(repeating: .infinity)
        var hi = SIMD3<Double>(repeating: -.infinity)
        for i in 0..<8 {
            let c = SIMD3<Double>(o.x + (i & 1 != 0 ? s.x : 0), o.y + (i & 2 != 0 ? s.y : 0), o.z + (i & 4 != 0 ? s.z : 0))
            let p = _point(m, c)
            lo = pointwiseMin(lo, p)
            hi = pointwiseMax(hi, p)
        }
        return (lo, hi)
    }
}

extension AffineTransform3D {
    @usableFromInline
    internal static func _to4x4(_ m: simd_double4x3) -> simd_double4x4 {
        let c = m.columns
        return simd_double4x4(columns: (SIMD4<Double>(c.0.x, c.0.y, c.0.z, 0), SIMD4<Double>(c.1.x, c.1.y, c.1.z, 0),
                                        SIMD4<Double>(c.2.x, c.2.y, c.2.z, 0), SIMD4<Double>(c.3.x, c.3.y, c.3.z, 1)))
    }

    @usableFromInline
    internal static func _to4x3(_ m: simd_double4x4) -> simd_double4x3 {
        let c = m.columns
        return simd_double4x3(columns: (SIMD3<Double>(c.0.x, c.0.y, c.0.z), SIMD3<Double>(c.1.x, c.1.y, c.1.z),
                                        SIMD3<Double>(c.2.x, c.2.y, c.2.z), SIMD3<Double>(c.3.x, c.3.y, c.3.z)))
    }

    @usableFromInline
    internal static func _isAffine(_ m: simd_double4x4) -> Bool {
        let c = m.columns
        return c.0.w == 0 && c.1.w == 0 && c.2.w == 0 && c.3.w == 1
    }

    @usableFromInline
    internal var _m4: simd_double4x4 {
        return AffineTransform3D._to4x4(matrix)
    }
}

// MARK: - Angle2D

extension Angle2D {
    public init<T>(radians: T) where T: BinaryFloatingPoint {
        self.init(radians: Double(radians))
    }

    public init<T>(degrees: T) where T: BinaryFloatingPoint {
        self.init(radians: Double(degrees) * Double.pi / 180)
    }

    public init(degrees: Double) {
        self.init(radians: degrees * Double.pi / 180)
    }

    public var degrees: Double {
        get { return radians * 180 / Double.pi }
        set { radians = newValue * Double.pi / 180 }
    }

    public static var zero: Angle2D {
        return Angle2D(radians: 0)
    }

    public static func radians(_ radians: Double) -> Angle2D {
        return Angle2D(radians: radians)
    }

    public static func degrees(_ degrees: Double) -> Angle2D {
        return Angle2D(radians: degrees * Double.pi / 180)
    }

    // em (-pi, pi]
    public var normalized: Angle2D {
        var r = radians.truncatingRemainder(dividingBy: 2 * Double.pi)
        if r <= -Double.pi {
            r += 2 * Double.pi
        } else if r > Double.pi {
            r -= 2 * Double.pi
        }
        return Angle2D(radians: r)
    }

    public static func acos(_ x: Double) -> Angle2D { return Angle2D(radians: Darwin.acos(x)) }
    public static func asin(_ x: Double) -> Angle2D { return Angle2D(radians: Darwin.asin(x)) }
    public static func atan(_ x: Double) -> Angle2D { return Angle2D(radians: Darwin.atan(x)) }
    public static func acosh(_ x: Double) -> Angle2D { return Angle2D(radians: Darwin.acosh(x)) }
    public static func asinh(_ x: Double) -> Angle2D { return Angle2D(radians: Darwin.asinh(x)) }
    public static func atanh(_ x: Double) -> Angle2D { return Angle2D(radians: Darwin.atanh(x)) }
    public static func atan2(y: Double, x: Double) -> Angle2D { return Angle2D(radians: Darwin.atan2(y, x)) }
}

public func cos(_ angle: Angle2D) -> Double { return Darwin.cos(angle.radians) }
public func sin(_ angle: Angle2D) -> Double { return Darwin.sin(angle.radians) }
public func tan(_ angle: Angle2D) -> Double { return Darwin.tan(angle.radians) }
public func cosh(_ angle: Angle2D) -> Double { return Darwin.cosh(angle.radians) }
public func sinh(_ angle: Angle2D) -> Double { return Darwin.sinh(angle.radians) }
public func tanh(_ angle: Angle2D) -> Double { return Darwin.tanh(angle.radians) }

extension Angle2D: @unchecked Sendable {}

extension Angle2D: Equatable {
    public static func == (lhs: Angle2D, rhs: Angle2D) -> Bool {
        return lhs.radians == rhs.radians
    }
}

extension Angle2D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(radians)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Angle2D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(radians)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        self.init(radians: try c.decode(Double.self))
    }
}

extension Angle2D: CustomStringConvertible {
    public var description: String {
        return "(radians: \(radians))"
    }
}

extension Angle2D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["radians": radians])
    }
}

extension Angle2D: Comparable {
    public static func < (lhs: Angle2D, rhs: Angle2D) -> Bool {
        return lhs.radians < rhs.radians
    }
}

extension Angle2D: AdditiveArithmetic {
    prefix public static func - (angle: Angle2D) -> Angle2D { return Angle2D(radians: -angle.radians) }
    prefix public static func + (angle: Angle2D) -> Angle2D { return angle }
    public static func + (lhs: Angle2D, rhs: Angle2D) -> Angle2D { return Angle2D(radians: lhs.radians + rhs.radians) }
    public static func += (lhs: inout Angle2D, rhs: Angle2D) { lhs = lhs + rhs }
    public static func - (lhs: Angle2D, rhs: Angle2D) -> Angle2D { return Angle2D(radians: lhs.radians - rhs.radians) }
    public static func -= (lhs: inout Angle2D, rhs: Angle2D) { lhs = lhs - rhs }
}

// MARK: - RotationAxis3D

extension RotationAxis3D {
    public static var x: RotationAxis3D { return RotationAxis3D(x: 1, y: 0, z: 0) }
    public static var y: RotationAxis3D { return RotationAxis3D(x: 0, y: 1, z: 0) }
    public static var z: RotationAxis3D { return RotationAxis3D(x: 0, y: 0, z: 1) }
    public static var xy: RotationAxis3D { return RotationAxis3D(x: 0.5.squareRoot(), y: 0.5.squareRoot(), z: 0) }
    public static var yz: RotationAxis3D { return RotationAxis3D(x: 0, y: 0.5.squareRoot(), z: 0.5.squareRoot()) }
    public static var xz: RotationAxis3D { return RotationAxis3D(x: 0.5.squareRoot(), y: 0, z: 0.5.squareRoot()) }
    public static var xyz: RotationAxis3D { return RotationAxis3D(x: (1.0 / 3).squareRoot(), y: (1.0 / 3).squareRoot(), z: (1.0 / 3).squareRoot()) }

    public init(x: Double = 0, y: Double = 0, z: Double = 0) {
        self.init(vector: SIMD3<Double>(x, y, z))
    }

    public var x: Double {
        get { return vector.x }
        set { vector.x = newValue }
    }

    public var y: Double {
        get { return vector.y }
        set { vector.y = newValue }
    }

    public var z: Double {
        get { return vector.z }
        set { vector.z = newValue }
    }

    public init(_ xyz: simd_double3) {
        self.init(vector: xyz)
    }

    public init(_ xyz: Vector3D) {
        self.init(vector: xyz.vector)
    }

    public init<T>(x: T, y: T, z: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Double>(Double(x), Double(y), Double(z)))
    }

    public var simd: simd_double3 {
        get { return vector }
        set { vector = newValue }
    }

    public static var zero: RotationAxis3D {
        return RotationAxis3D(vector: .zero)
    }

    public var isZero: Bool {
        return vector == .zero
    }
}

extension RotationAxis3D: @unchecked Sendable {}

extension RotationAxis3D: Equatable {
    public static func == (lhs: RotationAxis3D, rhs: RotationAxis3D) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension RotationAxis3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(vector.x)
        hasher.combine(vector.y)
        hasher.combine(vector.z)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension RotationAxis3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(vector.x)
        try c.encode(vector.y)
        try c.encode(vector.z)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Double.self)
        let b = try c.decode(Double.self)
        let d = try c.decode(Double.self)
        self.init(vector: SIMD3<Double>(a, b, d))
    }
}

extension RotationAxis3D: CustomStringConvertible {
    public var description: String {
        return "(x: \(vector.x), y: \(vector.y), z: \(vector.z))"
    }
}

extension RotationAxis3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["x": vector.x, "y": vector.y, "z": vector.z])
    }
}

// MARK: - Point3D

extension Point3D {
    public init(x: Double = 0, y: Double = 0, z: Double = 0) {
        self.init(vector: SIMD3<Double>(x, y, z))
    }

    public init(_ xyz: simd_double3) {
        self.init(vector: xyz)
    }

    public init(_ xyz: Vector3D) {
        self.init(vector: xyz.vector)
    }

    public init(_ size: Size3D) {
        self.init(vector: size.vector)
    }

    public init<T>(x: T, y: T, z: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Double>(Double(x), Double(y), Double(z)))
    }

    public var simd: simd_double3 {
        get { return vector }
        set { vector = newValue }
    }

    // o ponto visto como um volume vazio: a própria posição
    public var origin: Point3D {
        return self
    }

    public static var zero: Point3D { return Point3D(vector: .zero) }
    public static var infinity: Point3D { return Point3D(vector: SIMD3<Double>(repeating: .infinity)) }
    public var isZero: Bool { return vector == .zero }
    public var isFinite: Bool { return Vector3D._isFinite(vector) }
    public var isNaN: Bool { return Vector3D._isNaN(vector) }

    public func distance(to other: Point3D) -> Double {
        return Vector3D._length(other.vector - vector)
    }

    public func clamped(to rect: Rect3D) -> Point3D {
        let s = rect.standardized
        return Point3D(vector: pointwiseMin(pointwiseMax(vector, s.origin.vector), s.origin.vector + s.size.vector))
    }

    public mutating func clamp(to rect: Rect3D) {
        self = clamped(to: rect)
    }

    public func applying(_ transform: AffineTransform3D) -> Point3D {
        return Point3D(vector: ProjectiveTransform3D._point(transform._m4, vector))
    }

    public func applying(_ transform: ProjectiveTransform3D) -> Point3D {
        return Point3D(vector: ProjectiveTransform3D._point(transform.matrix, vector))
    }

    public func unapplying(_ transform: AffineTransform3D) -> Point3D {
        guard let inv = ProjectiveTransform3D._inverse(transform._m4) else { return Point3D.infinity }
        return Point3D(vector: ProjectiveTransform3D._point(inv, vector))
    }

    public func unapplying(_ transform: ProjectiveTransform3D) -> Point3D {
        guard let inv = ProjectiveTransform3D._inverse(transform.matrix) else { return Point3D.infinity }
        return Point3D(vector: ProjectiveTransform3D._point(inv, vector))
    }

    public func applying(_ pose: Pose3D) -> Point3D {
        return Point3D(vector: Rotation3D._act(pose.rotation.vector, vector) + pose.position.vector)
    }

    public func unapplying(_ pose: Pose3D) -> Point3D {
        return Point3D(vector: Rotation3D._act(Rotation3D._inverse(pose.rotation.vector), vector - pose.position.vector))
    }

    public func applying(_ scaledPose: ScaledPose3D) -> Point3D {
        return Point3D(vector: Rotation3D._act(scaledPose.rotation.vector, vector * scaledPose.scale) + scaledPose.position.vector)
    }

    public func unapplying(_ pose: ScaledPose3D) -> Point3D {
        let r = Rotation3D._act(Rotation3D._inverse(pose.rotation.vector), vector - pose.position.vector)
        return Point3D(vector: pose.scale == 0 ? SIMD3<Double>(repeating: .infinity) : r / pose.scale)
    }

    public func translated(by size: Size3D) -> Point3D {
        return Point3D(vector: vector + size.vector)
    }

    public func translated(by vector: Vector3D) -> Point3D {
        return Point3D(vector: self.vector + vector.vector)
    }

    public func rotated(by rotation: Rotation3D) -> Point3D {
        return Point3D(vector: Rotation3D._act(rotation.vector, vector))
    }

    public func rotated(by quaternion: simd_quatd) -> Point3D {
        return Point3D(vector: Rotation3D._act(quaternion.vector, vector))
    }

    public func rotated(by rotation: Rotation3D, around pivot: Point3D) -> Point3D {
        return Point3D(vector: Rotation3D._act(rotation.vector, vector - pivot.vector) + pivot.vector)
    }

    public func rotated(by quaternion: simd_quatd, around pivot: Point3D) -> Point3D {
        return Point3D(vector: Rotation3D._act(quaternion.vector, vector - pivot.vector) + pivot.vector)
    }

    public func isApproximatelyEqual(to other: Point3D, tolerance: Double = sqrt(.ulpOfOne)) -> Bool {
        return Vector3D._approx(vector, other.vector, tolerance)
    }
}

extension Point3D: @unchecked Sendable {}

extension Point3D: Equatable {
    public static func == (lhs: Point3D, rhs: Point3D) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Point3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(x)
        hasher.combine(y)
        hasher.combine(z)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Point3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(x)
        try c.encode(y)
        try c.encode(z)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Double.self)
        let b = try c.decode(Double.self)
        let d = try c.decode(Double.self)
        self.init(vector: SIMD3<Double>(a, b, d))
    }
}

extension Point3D: CustomStringConvertible {
    public var description: String {
        return "(x: \(x), y: \(y), z: \(z))"
    }
}

extension Point3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["x": x, "y": y, "z": z])
    }
}

extension Point3D {
    public static func + (lhs: Point3D, rhs: Size3D) -> Point3D { return Point3D(vector: lhs.vector + rhs.vector) }
    public static func += (lhs: inout Point3D, rhs: Size3D) { lhs = lhs + rhs }
    public static func + (lhs: Size3D, rhs: Point3D) -> Point3D { return Point3D(vector: lhs.vector + rhs.vector) }
    public static func - (lhs: Point3D, rhs: Size3D) -> Point3D { return Point3D(vector: lhs.vector - rhs.vector) }
    public static func -= (lhs: inout Point3D, rhs: Size3D) { lhs = lhs - rhs }
    public static func - (lhs: Size3D, rhs: Point3D) -> Point3D { return Point3D(vector: lhs.vector - rhs.vector) }
    prefix public static func - (point: Point3D) -> Point3D { return Point3D(vector: -point.vector) }
    public static func * (lhs: Double, rhs: Point3D) -> Point3D { return Point3D(vector: lhs * rhs.vector) }
    public static func *= (lhs: inout Point3D, rhs: Double) { lhs = lhs * rhs }
    public static func * (lhs: Point3D, rhs: Double) -> Point3D { return Point3D(vector: lhs.vector * rhs) }
    public static func / (lhs: Point3D, rhs: Double) -> Point3D { return Point3D(vector: lhs.vector / rhs) }
    public static func /= (lhs: inout Point3D, rhs: Double) { lhs = lhs / rhs }
    public static func * (lhs: AffineTransform3D, rhs: Point3D) -> Point3D { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3D, rhs: Point3D) -> Point3D { return rhs.applying(lhs) }
    public static func * (lhs: Pose3D, rhs: Point3D) -> Point3D { return rhs.applying(lhs) }
    public static func - (lhs: Point3D, rhs: Point3D) -> Vector3D { return Vector3D(vector: lhs.vector - rhs.vector) }
    public static func += (lhs: inout Point3D, rhs: Vector3D) { lhs = Point3D(vector: lhs.vector + rhs.vector) }
    public static func -= (lhs: inout Point3D, rhs: Vector3D) { lhs = Point3D(vector: lhs.vector - rhs.vector) }
}

// MARK: - Vector3D

extension Vector3D {
    public static var right: Vector3D { return Vector3D(x: 1, y: 0, z: 0) }
    public static var up: Vector3D { return Vector3D(x: 0, y: 1, z: 0) }
    public static var forward: Vector3D { return Vector3D(x: 0, y: 0, z: 1) }

    public init(x: Double = 0, y: Double = 0, z: Double = 0) {
        self.init(vector: SIMD3<Double>(x, y, z))
    }

    public init(_ xyz: simd_double3) {
        self.init(vector: xyz)
    }

    public init(_ size: Size3D) {
        self.init(vector: size.vector)
    }

    public init(_ point: Point3D) {
        self.init(vector: point.vector)
    }

    public init(_ axis: RotationAxis3D) {
        self.init(vector: axis.vector)
    }

    public init<T>(x: T, y: T, z: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Double>(Double(x), Double(y), Double(z)))
    }

    public var simd: simd_double3 {
        get { return vector }
        set { vector = newValue }
    }

    public static var zero: Vector3D { return Vector3D(vector: .zero) }
    public static var infinity: Vector3D { return Vector3D(vector: SIMD3<Double>(repeating: .infinity)) }
    public var isZero: Bool { return vector == .zero }
    public var isFinite: Bool { return Vector3D._isFinite(vector) }
    public var isNaN: Bool { return Vector3D._isNaN(vector) }

    public func dot(_ other: Vector3D) -> Double {
        return Vector3D._dot(vector, other.vector)
    }

    public func cross(_ other: Vector3D) -> Vector3D {
        return Vector3D(vector: Vector3D._cross(vector, other.vector))
    }

    public var normalized: Vector3D {
        return Vector3D(vector: Vector3D._normalize(vector))
    }

    public mutating func normalize() {
        self = normalized
    }

    // a projeção deste vetor sobre other
    public func projected(_ other: Vector3D) -> Vector3D {
        let d = Vector3D._dot(other.vector, other.vector)
        if d == 0 {
            return Vector3D.zero
        }
        return Vector3D(vector: other.vector * (Vector3D._dot(vector, other.vector) / d))
    }

    public func reflected(_ normal: Vector3D) -> Vector3D {
        let n = Vector3D._normalize(normal.vector)
        return Vector3D(vector: vector - 2 * Vector3D._dot(vector, n) * n)
    }

    public var length: Double {
        return Vector3D._length(vector)
    }

    public var lengthSquared: Double {
        return Vector3D._dot(vector, vector)
    }

    public func applying(_ transform: AffineTransform3D) -> Vector3D {
        return Vector3D(vector: ProjectiveTransform3D._vector(transform._m4, vector))
    }

    public func applying(_ transform: ProjectiveTransform3D) -> Vector3D {
        return Vector3D(vector: ProjectiveTransform3D._vector(transform.matrix, vector))
    }

    public func unapplying(_ transform: AffineTransform3D) -> Vector3D {
        guard let inv = ProjectiveTransform3D._inverse(transform._m4) else { return Vector3D.infinity }
        return Vector3D(vector: ProjectiveTransform3D._vector(inv, vector))
    }

    public func unapplying(_ transform: ProjectiveTransform3D) -> Vector3D {
        guard let inv = ProjectiveTransform3D._inverse(transform.matrix) else { return Vector3D.infinity }
        return Vector3D(vector: ProjectiveTransform3D._vector(inv, vector))
    }

    // um vetor não muda com a posição da pose, só com a rotação (e a escala)
    public func applying(_ pose: Pose3D) -> Vector3D {
        return Vector3D(vector: Rotation3D._act(pose.rotation.vector, vector))
    }

    public func unapplying(_ pose: Pose3D) -> Vector3D {
        return Vector3D(vector: Rotation3D._act(Rotation3D._inverse(pose.rotation.vector), vector))
    }

    public func applying(_ scaledPose: ScaledPose3D) -> Vector3D {
        return Vector3D(vector: Rotation3D._act(scaledPose.rotation.vector, vector * scaledPose.scale))
    }

    public func unapplying(_ scaledPose: ScaledPose3D) -> Vector3D {
        let r = Rotation3D._act(Rotation3D._inverse(scaledPose.rotation.vector), vector)
        return Vector3D(vector: scaledPose.scale == 0 ? SIMD3<Double>(repeating: .infinity) : r / scaledPose.scale)
    }

    public func rotated(by rotation: Rotation3D) -> Vector3D {
        return Vector3D(vector: Rotation3D._act(rotation.vector, vector))
    }

    public func rotated(by quaternion: simd_quatd) -> Vector3D {
        return Vector3D(vector: Rotation3D._act(quaternion.vector, vector))
    }

    public func rotation(to other: Vector3D) -> Rotation3D {
        return Rotation3D(vector: Rotation3D._between(vector, other.vector))
    }

    public func scaledBy(x: Double = 1, y: Double = 1, z: Double = 1) -> Vector3D {
        return Vector3D(vector: vector * SIMD3<Double>(x, y, z))
    }

    public func scaled(by size: Size3D) -> Vector3D {
        return Vector3D(vector: vector * size.vector)
    }

    public func uniformlyScaled(by scale: Double) -> Vector3D {
        return Vector3D(vector: vector * scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> Vector3D {
        return Vector3D(vector: Vector3D._shearVector(vector, shear))
    }

    public static func lerp(from: Vector3D, to: Vector3D, t: Vector3D) -> Vector3D {
        return Vector3D(vector: from.vector + (to.vector - from.vector) * t.vector)
    }

    public static func smoothstep(edge0: Vector3D, edge1: Vector3D, x: Vector3D) -> Vector3D {
        var r = SIMD3<Double>()
        for i in 0..<3 {
            let d = edge1.vector[i] - edge0.vector[i]
            var t = d == 0 ? (x.vector[i] < edge0.vector[i] ? 0 : 1) : (x.vector[i] - edge0.vector[i]) / d
            t = Swift.min(Swift.max(t, 0), 1)
            r[i] = t * t * (3 - 2 * t)
        }
        return Vector3D(vector: r)
    }
}

extension Vector3D: @unchecked Sendable {}

extension Vector3D: Equatable {
    public static func == (lhs: Vector3D, rhs: Vector3D) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Vector3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(x)
        hasher.combine(y)
        hasher.combine(z)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Vector3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(x)
        try c.encode(y)
        try c.encode(z)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Double.self)
        let b = try c.decode(Double.self)
        let d = try c.decode(Double.self)
        self.init(vector: SIMD3<Double>(a, b, d))
    }
}

extension Vector3D: CustomStringConvertible {
    public var description: String {
        return "(x: \(x), y: \(y), z: \(z))"
    }
}

extension Vector3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["x": x, "y": y, "z": z])
    }
}

extension Vector3D: AdditiveArithmetic {}

extension Vector3D {
    public static func + (lhs: Point3D, rhs: Vector3D) -> Point3D { return Point3D(vector: lhs.vector + rhs.vector) }
    public static func + (lhs: Vector3D, rhs: Point3D) -> Point3D { return Point3D(vector: lhs.vector + rhs.vector) }
    public static func - (lhs: Point3D, rhs: Vector3D) -> Point3D { return Point3D(vector: lhs.vector - rhs.vector) }
    public static func - (lhs: Vector3D, rhs: Point3D) -> Point3D { return Point3D(vector: lhs.vector - rhs.vector) }
    prefix public static func - (vector: Vector3D) -> Vector3D { return Vector3D(vector: -vector.vector) }
    public static func + (lhs: Vector3D, rhs: Vector3D) -> Vector3D { return Vector3D(vector: lhs.vector + rhs.vector) }
    public static func += (lhs: inout Vector3D, rhs: Vector3D) { lhs = lhs + rhs }
    public static func - (lhs: Vector3D, rhs: Vector3D) -> Vector3D { return Vector3D(vector: lhs.vector - rhs.vector) }
    public static func -= (lhs: inout Vector3D, rhs: Vector3D) { lhs = lhs - rhs }
    public static func * (lhs: Double, rhs: Vector3D) -> Vector3D { return Vector3D(vector: lhs * rhs.vector) }
    public static func * (lhs: Vector3D, rhs: Double) -> Vector3D { return Vector3D(vector: lhs.vector * rhs) }
    public static func *= (lhs: inout Vector3D, rhs: Double) { lhs = lhs * rhs }
    public static func / (lhs: Vector3D, rhs: Double) -> Vector3D { return Vector3D(vector: lhs.vector / rhs) }
    public static func /= (lhs: inout Vector3D, rhs: Double) { lhs = lhs / rhs }
    public static func * (lhs: AffineTransform3D, rhs: Vector3D) -> Vector3D { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3D, rhs: Vector3D) -> Vector3D { return rhs.applying(lhs) }
    public static func * (lhs: Pose3D, rhs: Vector3D) -> Vector3D { return rhs.applying(lhs) }
    public static func + (lhs: Size3D, rhs: Vector3D) -> Size3D { return Size3D(vector: lhs.vector + rhs.vector) }
    public static func + (lhs: Vector3D, rhs: Size3D) -> Size3D { return Size3D(vector: lhs.vector + rhs.vector) }
    public static func - (lhs: Size3D, rhs: Vector3D) -> Size3D { return Size3D(vector: lhs.vector - rhs.vector) }
    public static func - (lhs: Vector3D, rhs: Size3D) -> Size3D { return Size3D(vector: lhs.vector - rhs.vector) }
}

// MARK: - Size3D

extension Size3D {
    public static var one: Size3D { return Size3D(width: 1, height: 1, depth: 1) }

    public init(width: Double = 0, height: Double = 0, depth: Double = 0) {
        self.init(vector: SIMD3<Double>(width, height, depth))
    }

    public init(_ xyz: simd_double3) {
        self.init(vector: xyz)
    }

    public init(_ point: Point3D) {
        self.init(vector: point.vector)
    }

    public init(_ xyz: Vector3D) {
        self.init(vector: xyz.vector)
    }

    public init<T>(width: T, height: T, depth: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Double>(Double(width), Double(height), Double(depth)))
    }

    public var simd: simd_double3 {
        get { return vector }
        set { vector = newValue }
    }

    public static var zero: Size3D { return Size3D(vector: .zero) }
    public static var infinity: Size3D { return Size3D(vector: SIMD3<Double>(repeating: .infinity)) }
    public var isZero: Bool { return vector == .zero }
    public var isFinite: Bool { return Vector3D._isFinite(vector) }
    public var isNaN: Bool { return Vector3D._isNaN(vector) }

    public var size: Size3D {
        return self
    }

    // o tamanho da caixa envolvente da caixa (0, tamanho) transformada
    public func applying(_ transform: AffineTransform3D) -> Size3D {
        let (lo, hi) = ProjectiveTransform3D._box(transform._m4, .zero, vector)
        return Size3D(vector: hi - lo)
    }

    public func applying(_ transform: ProjectiveTransform3D) -> Size3D {
        let (lo, hi) = ProjectiveTransform3D._box(transform.matrix, .zero, vector)
        return Size3D(vector: hi - lo)
    }

    public func unapplying(_ transform: AffineTransform3D) -> Size3D {
        guard let inv = ProjectiveTransform3D._inverse(transform._m4) else { return Size3D.infinity }
        let (lo, hi) = ProjectiveTransform3D._box(inv, .zero, vector)
        return Size3D(vector: hi - lo)
    }

    public func unapplying(_ transform: ProjectiveTransform3D) -> Size3D {
        guard let inv = ProjectiveTransform3D._inverse(transform.matrix) else { return Size3D.infinity }
        let (lo, hi) = ProjectiveTransform3D._box(inv, .zero, vector)
        return Size3D(vector: hi - lo)
    }

    public func applying(_ pose: Pose3D) -> Size3D {
        return rotated(by: pose.rotation)
    }

    public func unapplying(_ pose: Pose3D) -> Size3D {
        return rotated(by: pose.rotation.inverse)
    }

    public func applying(_ scaledPose: ScaledPose3D) -> Size3D {
        return rotated(by: scaledPose.rotation).uniformlyScaled(by: abs(scaledPose.scale))
    }

    public func unapplying(_ scaledPose: ScaledPose3D) -> Size3D {
        let s = abs(scaledPose.scale)
        return rotated(by: scaledPose.rotation.inverse).uniformlyScaled(by: s == 0 ? .infinity : 1 / s)
    }

    public func rotated(by rotation: Rotation3D) -> Size3D {
        return applying(ProjectiveTransform3D(rotation: rotation))
    }

    public func rotated(by quaternion: simd_quatd) -> Size3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func scaledBy(x: Double = 1, y: Double = 1, z: Double = 1) -> Size3D {
        return Size3D(vector: vector * SIMD3<Double>(x, y, z))
    }

    public func scaled(by size: Size3D) -> Size3D {
        return Size3D(vector: vector * size.vector)
    }

    public func uniformlyScaled(by scale: Double) -> Size3D {
        return Size3D(vector: vector * scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> Size3D {
        let (lo, hi) = ProjectiveTransform3D._box(ProjectiveTransform3D._shearMatrix(shear), .zero, vector)
        return Size3D(vector: hi - lo)
    }

    // o tamanho como a caixa (0, tamanho)
    public func contains(_ other: Size3D) -> Bool {
        return Rect3D(origin: Point3D.zero, size: self).contains(Rect3D(origin: Point3D.zero, size: other))
    }

    public func contains(point: Point3D) -> Bool {
        return Rect3D(origin: Point3D.zero, size: self).contains(point: point)
    }

    public func union(_ other: Size3D) -> Size3D {
        return Size3D(vector: pointwiseMax(vector, other.vector))
    }

    public func intersection(_ other: Size3D) -> Size3D? {
        let r = pointwiseMin(vector, other.vector)
        if r.x < 0 || r.y < 0 || r.z < 0 {
            return nil
        }
        return Size3D(vector: r)
    }

    public func contains(anyOf points: [Point3D]) -> Bool {
        return points.contains { contains(point: $0) }
    }

    public func containsAny(of points: [Point3D]) -> Bool {
        return contains(anyOf: points)
    }
}

extension Size3D: @unchecked Sendable {}

extension Size3D: Equatable {
    public static func == (lhs: Size3D, rhs: Size3D) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Size3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(width)
        hasher.combine(height)
        hasher.combine(depth)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Size3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(width)
        try c.encode(height)
        try c.encode(depth)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Double.self)
        let b = try c.decode(Double.self)
        let d = try c.decode(Double.self)
        self.init(vector: SIMD3<Double>(a, b, d))
    }
}

extension Size3D: CustomStringConvertible {
    public var description: String {
        return "(width: \(width), height: \(height), depth: \(depth))"
    }
}

extension Size3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["width": width, "height": height, "depth": depth])
    }
}

extension Size3D: AdditiveArithmetic {}

extension Size3D {
    prefix public static func - (size: Size3D) -> Size3D { return Size3D(vector: -size.vector) }
    public static func + (lhs: Size3D, rhs: Size3D) -> Size3D { return Size3D(vector: lhs.vector + rhs.vector) }
    public static func += (lhs: inout Size3D, rhs: Size3D) { lhs = lhs + rhs }
    public static func - (lhs: Size3D, rhs: Size3D) -> Size3D { return Size3D(vector: lhs.vector - rhs.vector) }
    public static func -= (lhs: inout Size3D, rhs: Size3D) { lhs = lhs - rhs }
    public static func * (lhs: Double, rhs: Size3D) -> Size3D { return Size3D(vector: lhs * rhs.vector) }
    public static func * (lhs: Size3D, rhs: Double) -> Size3D { return Size3D(vector: lhs.vector * rhs) }
    public static func *= (lhs: inout Size3D, rhs: Double) { lhs = lhs * rhs }
    public static func / (lhs: Size3D, rhs: Double) -> Size3D { return Size3D(vector: lhs.vector / rhs) }
    public static func /= (lhs: inout Size3D, rhs: Double) { lhs = lhs / rhs }
    public static func * (lhs: AffineTransform3D, rhs: Size3D) -> Size3D { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3D, rhs: Size3D) -> Size3D { return rhs.applying(lhs) }
    public static func * (lhs: Pose3D, rhs: Size3D) -> Size3D { return rhs.applying(lhs) }
    public static func += (lhs: inout Size3D, rhs: Vector3D) { lhs = Size3D(vector: lhs.vector + rhs.vector) }
    public static func -= (lhs: inout Size3D, rhs: Vector3D) { lhs = Size3D(vector: lhs.vector - rhs.vector) }
}

// MARK: - Rect3D

extension Rect3D {
    public init(origin: simd_double3 = .zero, size: simd_double3) {
        self.init(origin: Point3D(vector: origin), size: Size3D(vector: size))
    }

    public init(origin: Vector3D = .zero, size: Vector3D) {
        self.init(origin: Point3D(vector: origin.vector), size: Size3D(vector: size.vector))
    }

    public init(center: simd_double3 = .zero, size: simd_double3) {
        self.init(origin: Point3D(vector: center - size / 2), size: Size3D(vector: size))
    }

    public init(center: Vector3D = .zero, size: Vector3D) {
        self.init(origin: Point3D(vector: center.vector - size.vector / 2), size: Size3D(vector: size.vector))
    }

    public init(center: Point3D, size: Size3D) {
        self.init(origin: Point3D(vector: center.vector - size.vector / 2), size: size)
    }

    // a menor caixa que contém os pontos (vazio: zero)
    public init(points: [Point3D]) {
        guard let first = points.first else {
            self.init(origin: Point3D.zero, size: Size3D.zero)
            return
        }
        var lo = first.vector
        var hi = first.vector
        for p in points.dropFirst() {
            lo = pointwiseMin(lo, p.vector)
            hi = pointwiseMax(hi, p.vector)
        }
        self.init(origin: Point3D(vector: lo), size: Size3D(vector: hi - lo))
    }

    public static var zero: Rect3D { return Rect3D(origin: Point3D.zero, size: Size3D.zero) }
    public static var infinity: Rect3D {
        return Rect3D(origin: Point3D(vector: SIMD3<Double>(repeating: -.infinity)), size: Size3D.infinity)
    }
    public var isZero: Bool { return origin.isZero && size.isZero }
    public var isFinite: Bool { return origin.isFinite && size.isFinite }
    public var isNaN: Bool { return origin.isNaN || size.isNaN }
    public var isEmpty: Bool { return size.width == 0 || size.height == 0 || size.depth == 0 }

    // a mesma caixa com tamanho não negativo
    public var standardized: Rect3D {
        let a = origin.vector
        let b = origin.vector + size.vector
        return Rect3D(origin: Point3D(vector: pointwiseMin(a, b)), size: Size3D(vector: abs(size.vector)))
    }

    public var min: Point3D { return standardized.origin }
    public var max: Point3D { let s = standardized; return Point3D(vector: s.origin.vector + s.size.vector) }
    public var center: Point3D { return Point3D(vector: origin.vector + size.vector / 2) }

    public var integral: Rect3D {
        let s = standardized
        let lo = s.origin.vector.rounded(.down)
        let hi = (s.origin.vector + s.size.vector).rounded(.up)
        return Rect3D(origin: Point3D(vector: lo), size: Size3D(vector: hi - lo))
    }

    public var minX: Double { return min.x }
    public var minY: Double { return min.y }
    public var minZ: Double { return min.z }
    public var midX: Double { return center.x }
    public var midY: Double { return center.y }
    public var midZ: Double { return center.z }
    public var maxX: Double { return max.x }
    public var maxY: Double { return max.y }
    public var maxZ: Double { return max.z }

    public var cornerPoints: [Point3D] {
        let o = origin.vector
        let s = size.vector
        return (0..<8).map { i in
            Point3D(vector: SIMD3<Double>(o.x + (i & 1 != 0 ? s.x : 0), o.y + (i & 2 != 0 ? s.y : 0),
                                          o.z + (i & 4 != 0 ? s.z : 0)))
        }
    }

    public func contains(_ other: Rect3D) -> Bool {
        let a = standardized
        let b = other.standardized
        let alo = a.origin.vector, ahi = a.origin.vector + a.size.vector
        let blo = b.origin.vector, bhi = b.origin.vector + b.size.vector
        return blo.x >= alo.x && blo.y >= alo.y && blo.z >= alo.z && bhi.x <= ahi.x && bhi.y <= ahi.y && bhi.z <= ahi.z
    }

    public func contains(point: Point3D) -> Bool {
        let a = standardized
        let lo = a.origin.vector, hi = a.origin.vector + a.size.vector
        let p = point.vector
        return p.x >= lo.x && p.y >= lo.y && p.z >= lo.z && p.x <= hi.x && p.y <= hi.y && p.z <= hi.z
    }

    public func contains(anyOf points: [Point3D]) -> Bool {
        return points.contains { contains(point: $0) }
    }

    public func containsAny(of points: [Point3D]) -> Bool {
        return contains(anyOf: points)
    }

    public func union(_ other: Rect3D) -> Rect3D {
        let a = standardized
        let b = other.standardized
        let lo = pointwiseMin(a.origin.vector, b.origin.vector)
        let hi = pointwiseMax(a.origin.vector + a.size.vector, b.origin.vector + b.size.vector)
        return Rect3D(origin: Point3D(vector: lo), size: Size3D(vector: hi - lo))
    }

    public func intersection(_ other: Rect3D) -> Rect3D? {
        let a = standardized
        let b = other.standardized
        let lo = pointwiseMax(a.origin.vector, b.origin.vector)
        let hi = pointwiseMin(a.origin.vector + a.size.vector, b.origin.vector + b.size.vector)
        if hi.x < lo.x || hi.y < lo.y || hi.z < lo.z {
            return nil
        }
        return Rect3D(origin: Point3D(vector: lo), size: Size3D(vector: hi - lo))
    }

    public func intersects(_ other: Rect3D) -> Bool {
        return intersection(other) != nil
    }

    // encolhe (valores positivos) ou cresce cada face
    public func inset(by dXYZ: Size3D) -> Rect3D {
        let s = standardized
        return Rect3D(origin: Point3D(vector: s.origin.vector + dXYZ.vector),
                      size: Size3D(vector: s.size.vector - 2 * dXYZ.vector))
    }

    public mutating func formInset(by dXYZ: Size3D) {
        self = inset(by: dXYZ)
    }

    public func distance(to other: Rect3D) -> Double {
        return center.distance(to: other.center)
    }

    public func rotation(to other: Rect3D) -> Rotation3D {
        return Vector3D(vector: center.vector).rotation(to: Vector3D(vector: other.center.vector))
    }

    public func translated(by size: Size3D) -> Rect3D {
        return Rect3D(origin: Point3D(vector: origin.vector + size.vector), size: self.size)
    }

    public func translated(by vector: Vector3D) -> Rect3D {
        return Rect3D(origin: Point3D(vector: origin.vector + vector.vector), size: size)
    }

    internal func _boxed(_ m: simd_double4x4) -> Rect3D {
        let (lo, hi) = ProjectiveTransform3D._box(m, origin.vector, size.vector)
        return Rect3D(origin: Point3D(vector: lo), size: Size3D(vector: hi - lo))
    }

    public func applying(_ transform: AffineTransform3D) -> Rect3D {
        return _boxed(transform._m4)
    }

    public func applying(_ transform: ProjectiveTransform3D) -> Rect3D {
        return _boxed(transform.matrix)
    }

    public func unapplying(_ transform: AffineTransform3D) -> Rect3D {
        guard let inv = ProjectiveTransform3D._inverse(transform._m4) else { return Rect3D.infinity }
        return _boxed(inv)
    }

    public func unapplying(_ transform: ProjectiveTransform3D) -> Rect3D {
        guard let inv = ProjectiveTransform3D._inverse(transform.matrix) else { return Rect3D.infinity }
        return _boxed(inv)
    }

    public func applying(_ pose: Pose3D) -> Rect3D {
        return _boxed(ProjectiveTransform3D(pose: pose).matrix)
    }

    public func unapplying(_ pose: Pose3D) -> Rect3D {
        return _boxed(ProjectiveTransform3D(pose: pose.inverse).matrix)
    }

    public func applying(_ scaledPose: ScaledPose3D) -> Rect3D {
        return _boxed(ProjectiveTransform3D(scaledPose: scaledPose).matrix)
    }

    public func unapplying(_ scaledPose: ScaledPose3D) -> Rect3D {
        return _boxed(ProjectiveTransform3D(scaledPose: scaledPose.inverse).matrix)
    }

    public func rotated(by rotation: Rotation3D) -> Rect3D {
        return _boxed(ProjectiveTransform3D(rotation: rotation).matrix)
    }

    public func rotated(by quaternion: simd_quatd) -> Rect3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func rotated(by rotation: Rotation3D, around pivot: Point3D) -> Rect3D {
        return translated(by: Vector3D(vector: -pivot.vector)).rotated(by: rotation)
            .translated(by: Vector3D(vector: pivot.vector))
    }

    public func scaledBy(x: Double = 1, y: Double = 1, z: Double = 1) -> Rect3D {
        return standardized._boxed(ProjectiveTransform3D(scale: Size3D(width: x, height: y, depth: z)).matrix)
    }

    public func scaled(by size: Size3D) -> Rect3D {
        return scaledBy(x: size.width, y: size.height, z: size.depth)
    }

    public func uniformlyScaled(by scale: Double) -> Rect3D {
        return scaledBy(x: scale, y: scale, z: scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> Rect3D {
        return _boxed(ProjectiveTransform3D._shearMatrix(shear))
    }
}

extension Rect3D: @unchecked Sendable {}

extension Rect3D: Equatable {
    public static func == (lhs: Rect3D, rhs: Rect3D) -> Bool {
        return lhs.origin == rhs.origin && lhs.size == rhs.size
    }
}

extension Rect3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(origin)
        hasher.combine(size)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Rect3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(origin)
        try c.encode(size)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let o = try c.decode(Point3D.self)
        let s = try c.decode(Size3D.self)
        self.init(origin: o, size: s)
    }
}

extension Rect3D: CustomStringConvertible {
    public var description: String {
        return "(origin: \(origin), size: \(size))"
    }
}

extension Rect3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["origin": origin, "size": size])
    }
}

extension Rect3D {
    public static func * (lhs: AffineTransform3D, rhs: Rect3D) -> Rect3D { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3D, rhs: Rect3D) -> Rect3D { return rhs.applying(lhs) }
    public static func * (lhs: Pose3D, rhs: Rect3D) -> Rect3D { return rhs.applying(lhs) }
}

// MARK: - Ray3D

extension Ray3D {
    public init(origin: Point3D = .zero, direction: Vector3D) {
        self.init()
        self.origin = origin
        self.direction = direction
    }

    public init(origin: simd_double3 = .zero, direction: simd_double3) {
        self.init()
        self.origin = Point3D(vector: origin)
        self.direction = Vector3D(vector: direction)
    }

    public static var zero: Ray3D { return Ray3D(origin: Point3D.zero, direction: Vector3D.zero) }
    public static var infinity: Ray3D { return Ray3D(origin: Point3D.infinity, direction: Vector3D.infinity) }
    public var isNaN: Bool { return origin.isNaN || direction.isNaN }
    public var isFinite: Bool { return origin.isFinite && direction.isFinite }
    public var isZero: Bool { return origin.isZero && direction.isZero }

    // método das placas (slabs): o raio parte da origem e só vale t >= 0
    public func intersects(_ rect: Rect3D) -> Bool {
        let r = rect.standardized
        let lo = r.origin.vector, hi = r.origin.vector + r.size.vector
        let o = origin.vector, d = direction.vector
        var tmin: Double = 0
        var tmax = Double.infinity
        for i in 0..<3 {
            if d[i] == 0 {
                if o[i] < lo[i] || o[i] > hi[i] {
                    return false
                }
            } else {
                var t1 = (lo[i] - o[i]) / d[i]
                var t2 = (hi[i] - o[i]) / d[i]
                if t1 > t2 {
                    swap(&t1, &t2)
                }
                tmin = Swift.max(tmin, t1)
                tmax = Swift.min(tmax, t2)
                if tmin > tmax {
                    return false
                }
            }
        }
        return true
    }

    public func intersects(sphereOrigin: Point3D, sphereRadius: Double) -> Bool {
        let d = Vector3D._normalize(direction.vector)
        let oc = sphereOrigin.vector - origin.vector
        let t = Swift.max(Vector3D._dot(oc, d), 0)
        let closest = origin.vector + d * t
        return Vector3D._length(sphereOrigin.vector - closest) <= sphereRadius
    }

    public func applying(_ pose: Pose3D) -> Ray3D {
        return Ray3D(origin: origin.applying(pose), direction: direction.applying(pose))
    }

    public mutating func apply(_ pose: Pose3D) {
        self = applying(pose)
    }

    public func unapplying(_ pose: Pose3D) -> Ray3D {
        return Ray3D(origin: origin.unapplying(pose), direction: direction.unapplying(pose))
    }

    public func applying(_ scaledPose: ScaledPose3D) -> Ray3D {
        return Ray3D(origin: origin.applying(scaledPose), direction: direction.applying(scaledPose))
    }

    public func unapplying(_ scaledPose: ScaledPose3D) -> Ray3D {
        return Ray3D(origin: origin.unapplying(scaledPose), direction: direction.unapplying(scaledPose))
    }

    public func applying(_ transform: AffineTransform3D) -> Ray3D {
        return Ray3D(origin: origin.applying(transform), direction: direction.applying(transform))
    }

    public func unapplying(_ transform: AffineTransform3D) -> Ray3D {
        return Ray3D(origin: origin.unapplying(transform), direction: direction.unapplying(transform))
    }

    public func applying(_ transform: ProjectiveTransform3D) -> Ray3D {
        let o = origin.applying(transform)
        let p = Point3D(vector: origin.vector + direction.vector).applying(transform)
        return Ray3D(origin: o, direction: Vector3D(vector: p.vector - o.vector))
    }

    public func unapplying(_ transform: ProjectiveTransform3D) -> Ray3D {
        let o = origin.unapplying(transform)
        let p = Point3D(vector: origin.vector + direction.vector).unapplying(transform)
        return Ray3D(origin: o, direction: Vector3D(vector: p.vector - o.vector))
    }

    public func rotated(by rotation: Rotation3D, around pivot: Point3D) -> Ray3D {
        return Ray3D(origin: origin.rotated(by: rotation, around: pivot), direction: direction.rotated(by: rotation))
    }

    public func rotated(by quaternion: simd_quatd, around pivot: Point3D) -> Ray3D {
        return rotated(by: Rotation3D(quaternion: quaternion), around: pivot)
    }

    public func rotated(by rotation: Rotation3D) -> Ray3D {
        return Ray3D(origin: origin.rotated(by: rotation), direction: direction.rotated(by: rotation))
    }

    public func rotated(by quaternion: simd_quatd) -> Ray3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func translated(by size: Size3D) -> Ray3D {
        return Ray3D(origin: origin.translated(by: size), direction: direction)
    }

    public func translated(by vector: Vector3D) -> Ray3D {
        return Ray3D(origin: origin.translated(by: vector), direction: direction)
    }
}

extension Ray3D: @unchecked Sendable {}

extension Ray3D: Equatable {
    public static func == (lhs: Ray3D, rhs: Ray3D) -> Bool {
        return lhs.origin == rhs.origin && lhs.direction == rhs.direction
    }
}

extension Ray3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(origin)
        hasher.combine(direction)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Ray3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(origin)
        try c.encode(direction)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let o = try c.decode(Point3D.self)
        let d = try c.decode(Vector3D.self)
        self.init(origin: o, direction: d)
    }
}

extension Ray3D: CustomStringConvertible {
    public var description: String {
        return "(origin: \(origin), direction: \(direction))"
    }
}

extension Ray3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["origin": origin, "direction": direction])
    }
}

extension Ray3D {
    public static func * (lhs: Pose3D, rhs: Ray3D) -> Ray3D { return rhs.applying(lhs) }
}

// MARK: - Rotation3D

extension Rotation3D {
    internal init(vector q: SIMD4<Double>) {
        self.init(quaternion: simd_quatd(vector: q))
    }

    public init() {
        self.init(vector: SIMD4<Double>(0, 0, 0, 1))
    }

    public init(_ quaternion: simd_quatd) {
        self.init(vector: quaternion.vector)
    }

    public init(angle: Angle2D, axis: RotationAxis3D) {
        self.init(vector: Rotation3D._axisAngle(axis.vector, angle.radians))
    }

    public init(axis: RotationAxis3D, angle: Angle2D) {
        self.init(vector: Rotation3D._axisAngle(axis.vector, angle.radians))
    }

    public init(eulerAngles: EulerAngles) {
        let a = eulerAngles.angles
        let qx = Rotation3D._axisAngle(SIMD3<Double>(1, 0, 0), a.x)
        let qy = Rotation3D._axisAngle(SIMD3<Double>(0, 1, 0), a.y)
        let qz = Rotation3D._axisAngle(SIMD3<Double>(0, 0, 1), a.z)
        switch eulerAngles.order.rawValue {
        case 0x0002:
            // z, depois x, depois y em torno dos eixos do mundo
            self.init(vector: Rotation3D._mul(qy, Rotation3D._mul(qx, qz)))
        default:
            // x, depois y, depois z em torno dos eixos do mundo
            self.init(vector: Rotation3D._mul(qz, Rotation3D._mul(qy, qx)))
        }
    }

    public func eulerAngles(order: __SPEulerAngleOrder) -> EulerAngles {
        let q = vector
        let zxy = order.rawValue == 0x0002
        let ix = zxy ? q.z : q.x
        let iy = zxy ? q.x : q.y
        let iz = zxy ? q.y : q.z
        let r = q.w
        let a = Darwin.atan2(2 * (r * ix + iy * iz), 1 - 2 * (ix * ix + iy * iy))
        let b = Darwin.asin(Swift.min(Swift.max(2 * (r * iy - iz * ix), -1), 1))
        let c = Darwin.atan2(2 * (r * iz + ix * iy), 1 - 2 * (iy * iy + iz * iz))
        if zxy {
            return EulerAngles(angles: SIMD3<Double>(b, c, a), order: order)
        }
        return EulerAngles(angles: SIMD3<Double>(a, b, c), order: order)
    }

    public init(forward: Vector3D, up: Vector3D) {
        self.init(vector: Rotation3D._lookRotation(forward.vector, up.vector))
    }

    public init(forward: Vector3D) {
        self.init(vector: Rotation3D._lookRotation(forward.vector, SIMD3<Double>(0, 1, 0)))
    }

    public init(position: Point3D = Point3D(x: 0, y: 0, z: 0), target: Point3D, up: Vector3D = Vector3D(x: 0, y: 1, z: 0)) {
        self.init(vector: Rotation3D._lookRotation(target.vector - position.vector, up.vector))
    }

    public init(eye: Point3D, target: Point3D, up: Vector3D = Vector3D(x: 0, y: 1, z: 0)) {
        self.init(vector: Rotation3D._lookRotation(target.vector - eye.vector, up.vector))
    }

    public init(quaternion: simd_quatd) {
        self.init(vector: quaternion.vector)
    }

    public static var identity: Rotation3D { return Rotation3D(vector: SIMD4<Double>(0, 0, 0, 1)) }
    public static var zero: Rotation3D { return Rotation3D(vector: SIMD4<Double>(0, 0, 0, 1)) }

    public var isIdentity: Bool {
        let q = vector
        return q.x == 0 && q.y == 0 && q.z == 0 && abs(q.w) == 1
    }

    public var isZero: Bool {
        return isIdentity
    }

    public var inverse: Rotation3D {
        return Rotation3D(vector: Rotation3D._inverse(vector))
    }

    public var angle: Angle2D {
        get {
            let q = Rotation3D._normalize(vector)
            return Angle2D(radians: 2 * Darwin.atan2(Vector3D._length(SIMD3<Double>(q.x, q.y, q.z)), q.w))
        }
        set {
            self = Rotation3D(angle: newValue, axis: axis)
        }
    }

    public var axis: RotationAxis3D {
        get {
            let v = SIMD3<Double>(vector.x, vector.y, vector.z)
            let l = Vector3D._length(v)
            return RotationAxis3D(vector: l > 0 ? v / l : SIMD3<Double>(0, 0, 1))
        }
        set {
            self = Rotation3D(angle: angle, axis: newValue)
        }
    }

    public func rotated(by rotation: Rotation3D) -> Rotation3D {
        return Rotation3D(vector: Rotation3D._mul(rotation.vector, vector))
    }

    public func rotated(by quaternion: simd_quatd) -> Rotation3D {
        return Rotation3D(vector: Rotation3D._mul(quaternion.vector, vector))
    }

    public enum SlerpPath {
        case shortest
        case longest
        case automatic
    }

    public static func slerp(from: Rotation3D, to: Rotation3D, t: Double, along path: SlerpPath = .shortest) -> Rotation3D {
        let a = Rotation3D._normalize(from.vector)
        var b = Rotation3D._normalize(to.vector)
        var d = (a * b).sum()
        switch path {
        case .shortest, .automatic:
            if d < 0 {
                b = -b
                d = -d
            }
        case .longest:
            if d > 0 {
                b = -b
                d = -d
            }
        }
        if abs(d) > 1 - 1e-9 {
            return Rotation3D(vector: Rotation3D._normalize(a + (b - a) * t))
        }
        let th = Darwin.acos(Swift.min(Swift.max(d, -1), 1))
        let s = Darwin.sin(th)
        let wa = Darwin.sin((1 - t) * th) / s
        let wb = Darwin.sin(t * th) / s
        return Rotation3D(vector: Rotation3D._normalize(a * wa + b * wb))
    }

    // spline de quatérnios (squad) entre r1 e r2, com r0 e r3 como vizinhos
    public static func spline(leftEndpoint r0: Rotation3D, from r1: Rotation3D, to r2: Rotation3D,
                              rightEndpoint r3: Rotation3D, t: Double) -> Rotation3D {
        func ctrl(_ prev: Rotation3D, _ cur: Rotation3D, _ next: Rotation3D) -> Rotation3D {
            let inv = cur.inverse
            let l1 = Rotation3D._log(Rotation3D._mul(inv.vector, next.vector))
            let l2 = Rotation3D._log(Rotation3D._mul(inv.vector, prev.vector))
            let e = Rotation3D._exp(-(l1 + l2) / 4)
            return Rotation3D(vector: Rotation3D._mul(cur.vector, e))
        }
        let s1 = ctrl(r0, r1, r2)
        let s2 = ctrl(r1, r2, r3)
        let a = slerp(from: r1, to: r2, t: t)
        let b = slerp(from: s1, to: s2, t: t)
        return slerp(from: a, to: b, t: 2 * t * (1 - t), along: .automatic)
    }

    @usableFromInline
    internal static func _log(_ q: SIMD4<Double>) -> SIMD3<Double> {
        let v = SIMD3<Double>(q.x, q.y, q.z)
        let l = Vector3D._length(v)
        if l < 1e-12 {
            return .zero
        }
        return v / l * Darwin.atan2(l, q.w)
    }

    @usableFromInline
    internal static func _exp(_ v: SIMD3<Double>) -> SIMD4<Double> {
        let th = Vector3D._length(v)
        if th < 1e-12 {
            return SIMD4<Double>(0, 0, 0, 1)
        }
        let s = Darwin.sin(th) / th
        return SIMD4<Double>(v.x * s, v.y * s, v.z * s, Darwin.cos(th))
    }

    // decomposição balanço-torção: self = swing * twist, com twist em torno de twistAxis
    public func swingTwist(twistAxis: RotationAxis3D) -> (swing: Rotation3D, twist: Rotation3D) {
        let t = twist(twistAxis: twistAxis)
        return (swing: Rotation3D(vector: Rotation3D._mul(vector, Rotation3D._inverse(t.vector))), twist: t)
    }

    public func twist(twistAxis: RotationAxis3D) -> Rotation3D {
        let a = Vector3D._normalize(twistAxis.vector)
        let v = SIMD3<Double>(vector.x, vector.y, vector.z)
        let p = a * Vector3D._dot(v, a)
        let q = SIMD4<Double>(p.x, p.y, p.z, vector.w)
        if (q * q).sum() < 1e-24 {
            return Rotation3D.identity
        }
        return Rotation3D(vector: Rotation3D._normalize(q))
    }

    public func swing(twistAxis: RotationAxis3D) -> Rotation3D {
        return swingTwist(twistAxis: twistAxis).swing
    }

    public func isApproximatelyEqual(to other: Rotation3D, tolerance: Double = sqrt(.ulpOfOne)) -> Bool {
        let a = vector, b = other.vector
        let d1 = a - b, d2 = a + b
        let m1 = Swift.max(Swift.max(abs(d1.x), abs(d1.y)), Swift.max(abs(d1.z), abs(d1.w)))
        let m2 = Swift.max(Swift.max(abs(d2.x), abs(d2.y)), Swift.max(abs(d2.z), abs(d2.w)))
        return Swift.min(m1, m2) <= tolerance
    }
}

extension Rotation3D: @unchecked Sendable {}

extension Rotation3D.SlerpPath: @unchecked Sendable {}
extension Rotation3D.SlerpPath: Equatable {}
extension Rotation3D.SlerpPath: Hashable {}

extension Rotation3D: Equatable {
    public static func == (lhs: Rotation3D, rhs: Rotation3D) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Rotation3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(vector.x)
        hasher.combine(vector.y)
        hasher.combine(vector.z)
        hasher.combine(vector.w)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Rotation3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(vector.x)
        try c.encode(vector.y)
        try c.encode(vector.z)
        try c.encode(vector.w)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Double.self)
        let b = try c.decode(Double.self)
        let d = try c.decode(Double.self)
        let w = try c.decode(Double.self)
        self.init(vector: SIMD4<Double>(a, b, d, w))
    }
}

extension Rotation3D: CustomStringConvertible {
    public var description: String {
        return "(angle: \(angle), axis: \(axis))"
    }
}

extension Rotation3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["angle": angle, "axis": axis])
    }
}

extension Rotation3D {
    // o produto por escalar escala o ângulo
    public static func * (lhs: Rotation3D, rhs: Double) -> Rotation3D {
        return Rotation3D(angle: Angle2D(radians: lhs.angle.radians * rhs), axis: lhs.axis)
    }

    public static func * (lhs: Double, rhs: Rotation3D) -> Rotation3D {
        return rhs * lhs
    }

    public static func * (lhs: Rotation3D, rhs: Rotation3D) -> Rotation3D {
        return Rotation3D(vector: Rotation3D._mul(lhs.vector, rhs.vector))
    }

    public static func *= (lhs: inout Rotation3D, rhs: Rotation3D) {
        lhs = lhs * rhs
    }
}

// MARK: - Pose3D

extension Pose3D {
    public init(position: Point3D = .zero, rotation: Rotation3D) {
        self.init()
        self.position = position
        self.rotation = rotation
    }

    public init(position: simd_double3 = .zero, rotation: simd_quatd) {
        self.init()
        self.position = Point3D(vector: position)
        self.rotation = Rotation3D(quaternion: rotation)
    }

    public init(position: Point3D = .zero, target: Point3D, up: Vector3D = Vector3D(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = position
        self.rotation = Rotation3D(position: position, target: target, up: up)
    }

    public init(forward: Vector3D, up: Vector3D = Vector3D(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = Point3D.zero
        self.rotation = Rotation3D(forward: forward, up: up)
    }

    // só quando a matriz é rotação + translação (sem escala, cisalhamento ou projeção)
    public init?(_ matrix: simd_double4x4) {
        guard let s = ScaledPose3D(matrix), abs(s.scale - 1) <= 1e-6 else { return nil }
        self.init()
        self.position = s.position
        self.rotation = s.rotation
    }

    public init?(matrix: simd_double4x4) {
        self.init(matrix)
    }

    public init?(transform: AffineTransform3D) {
        self.init(AffineTransform3D._to4x4(transform.matrix))
    }

    public init?(transform: ProjectiveTransform3D) {
        self.init(transform.matrix)
    }

    public var matrix: simd_double4x4 {
        return ProjectiveTransform3D._from(scale: SIMD3<Double>(1, 1, 1), rotation: rotation.vector, translation: position.vector)
    }

    public var inverse: Pose3D {
        let ri = rotation.inverse
        return Pose3D(position: Point3D(vector: -Rotation3D._act(ri.vector, position.vector)), rotation: ri)
    }

    // self depois de transform: x -> self(transform(x))
    public func concatenating(_ transform: Pose3D) -> Pose3D {
        return Pose3D(position: transform.position.applying(self), rotation: rotation * transform.rotation)
    }

    public func concatenating(_ transform: ScaledPose3D) -> ScaledPose3D {
        return ScaledPose3D(position: self.position, rotation: self.rotation, scale: 1).concatenating(transform)
    }

    public static var identity: Pose3D {
        return Pose3D(position: Point3D.zero, rotation: Rotation3D.identity)
    }

    public var isIdentity: Bool {
        return position.isZero && rotation.isIdentity
    }

    // espelhar não é rotação: a pose guarda a posição espelhada e a rotação conjugada pelo espelho
    public func flipped(along axis: Axis3D) -> Pose3D {
        let f = ProjectiveTransform3D._flipMatrix(axis)
        let p = ProjectiveTransform3D._point(f, position.vector)
        let (c0, c1, c2) = Rotation3D._columns(rotation.vector)
        let s = SIMD3<Double>(f.columns.0.x, f.columns.1.y, f.columns.2.z)
        let m0 = s * c0 * s.x, m1 = s * c1 * s.y, m2 = s * c2 * s.z
        return Pose3D(position: Point3D(vector: p), rotation: Rotation3D(vector: Rotation3D._fromMatrix(m0, m1, m2)))
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    public func translated(by size: Size3D) -> Pose3D {
        return Pose3D(position: position.translated(by: size), rotation: rotation)
    }

    public func translated(by offset: Vector3D) -> Pose3D {
        return Pose3D(position: position.translated(by: offset), rotation: rotation)
    }

    public func rotated(by rotation: Rotation3D) -> Pose3D {
        return Pose3D(position: position.rotated(by: rotation), rotation: rotation * self.rotation)
    }

    public func rotated(by quaternion: simd_quatd) -> Pose3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func isApproximatelyEqual(to other: Pose3D, tolerance: Double = sqrt(.ulpOfOne)) -> Bool {
        return position.isApproximatelyEqual(to: other.position, tolerance: tolerance)
            && rotation.isApproximatelyEqual(to: other.rotation, tolerance: tolerance)
    }
}

extension Pose3D: @unchecked Sendable {}

extension Pose3D: Equatable {
    public static func == (lhs: Pose3D, rhs: Pose3D) -> Bool {
        return lhs.position == rhs.position && lhs.rotation == rhs.rotation
    }
}

extension Pose3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(position)
        hasher.combine(rotation)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Pose3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(position)
        try c.encode(rotation)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let p = try c.decode(Point3D.self)
        let r = try c.decode(Rotation3D.self)
        self.init(position: p, rotation: r)
    }
}

extension Pose3D: CustomStringConvertible {
    public var description: String {
        return "(position: \(position), rotation: \(rotation))"
    }
}

extension Pose3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["position": position, "rotation": rotation])
    }
}

extension Pose3D {
    public static func * (lhs: Pose3D, rhs: Pose3D) -> Pose3D { return lhs.concatenating(rhs) }
    public static func *= (lhs: inout Pose3D, rhs: Pose3D) { lhs = lhs * rhs }
}

// MARK: - ScaledPose3D

extension ScaledPose3D {
    public init(position: Point3D = .zero, rotation: Rotation3D, scale: Double = 1) {
        self.init()
        self.position = position
        self.rotation = rotation
        self.scale = scale
    }

    public init(position: simd_double3 = .zero, rotation: simd_quatd, scale: Double = 1) {
        self.init()
        self.position = Point3D(vector: position)
        self.rotation = Rotation3D(quaternion: rotation)
        self.scale = scale
    }

    public init(position: Point3D = .zero, target: Point3D, scale: Double = 1, up: Vector3D = Vector3D(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = position
        self.rotation = Rotation3D(position: position, target: target, up: up)
        self.scale = scale
    }

    public init(forward: Vector3D, scale: Double = 1, up: Vector3D = Vector3D(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = Point3D.zero
        self.rotation = Rotation3D(forward: forward, up: up)
        self.scale = scale
    }

    // só quando a matriz é rotação, escala uniforme positiva e translação
    public init?(_ matrix: simd_double4x4) {
        let c = matrix.columns
        guard c.0.w == 0, c.1.w == 0, c.2.w == 0, c.3.w == 1 else { return nil }
        let a0 = SIMD3<Double>(c.0.x, c.0.y, c.0.z)
        let a1 = SIMD3<Double>(c.1.x, c.1.y, c.1.z)
        let a2 = SIMD3<Double>(c.2.x, c.2.y, c.2.z)
        let s = Vector3D._length(a0)
        guard s > 0, abs(Vector3D._length(a1) - s) <= 1e-6 * s, abs(Vector3D._length(a2) - s) <= 1e-6 * s else { return nil }
        let r0 = a0 / s, r1 = a1 / s, r2 = a2 / s
        guard abs(Vector3D._dot(r0, r1)) <= 1e-6, abs(Vector3D._dot(r0, r2)) <= 1e-6, abs(Vector3D._dot(r1, r2)) <= 1e-6,
              Vector3D._dot(Vector3D._cross(r0, r1), r2) > 0 else { return nil }
        self.init()
        self.position = Point3D(vector: SIMD3<Double>(c.3.x, c.3.y, c.3.z))
        self.rotation = Rotation3D(vector: Rotation3D._fromMatrix(r0, r1, r2))
        self.scale = s
    }

    public init?(transform: AffineTransform3D) {
        self.init(AffineTransform3D._to4x4(transform.matrix))
    }

    public init?(transform: ProjectiveTransform3D) {
        self.init(transform.matrix)
    }

    public var matrix: simd_double4x4 {
        return ProjectiveTransform3D._from(scale: SIMD3<Double>(repeating: scale), rotation: rotation.vector,
                                           translation: position.vector)
    }

    public var inverse: ScaledPose3D {
        let ri = rotation.inverse
        let si = scale == 0 ? Double.infinity : 1 / scale
        return ScaledPose3D(position: Point3D(vector: -Rotation3D._act(ri.vector, position.vector) * si), rotation: ri, scale: si)
    }

    public func concatenating(_ transform: ScaledPose3D) -> ScaledPose3D {
        return ScaledPose3D(position: transform.position.applying(self), rotation: rotation * transform.rotation,
                            scale: scale * transform.scale)
    }

    public func concatenating(_ transform: Pose3D) -> ScaledPose3D {
        return ScaledPose3D(position: transform.position.applying(self), rotation: rotation * transform.rotation, scale: scale)
    }

    public static var identity: ScaledPose3D {
        return ScaledPose3D(position: Point3D.zero, rotation: Rotation3D.identity, scale: 1)
    }

    public var isIdentity: Bool {
        return position.isZero && rotation.isIdentity && scale == 1
    }

    public func flipped(along axis: Axis3D) -> ScaledPose3D {
        let p = Pose3D(position: position, rotation: rotation).flipped(along: axis)
        return ScaledPose3D(position: p.position, rotation: p.rotation, scale: scale)
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    public func translated(by size: Size3D) -> ScaledPose3D {
        return ScaledPose3D(position: position.translated(by: size), rotation: rotation, scale: scale)
    }

    public func translated(by offset: Vector3D) -> ScaledPose3D {
        return ScaledPose3D(position: position.translated(by: offset), rotation: rotation, scale: scale)
    }

    public func rotated(by rotation: Rotation3D) -> ScaledPose3D {
        return ScaledPose3D(position: position.rotated(by: rotation), rotation: rotation * self.rotation, scale: scale)
    }

    public func rotated(by quaternion: simd_quatd) -> ScaledPose3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func isApproximatelyEqual(to other: ScaledPose3D, tolerance: Double = sqrt(.ulpOfOne)) -> Bool {
        return position.isApproximatelyEqual(to: other.position, tolerance: tolerance)
            && rotation.isApproximatelyEqual(to: other.rotation, tolerance: tolerance)
            && abs(scale - other.scale) <= tolerance
    }
}

extension ScaledPose3D: @unchecked Sendable {}

extension ScaledPose3D: Equatable {
    public static func == (lhs: ScaledPose3D, rhs: ScaledPose3D) -> Bool {
        return lhs.position == rhs.position && lhs.rotation == rhs.rotation && lhs.scale == rhs.scale
    }
}

extension ScaledPose3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(position)
        hasher.combine(rotation)
        hasher.combine(scale)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension ScaledPose3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(position)
        try c.encode(rotation)
        try c.encode(scale)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let p = try c.decode(Point3D.self)
        let r = try c.decode(Rotation3D.self)
        let s = try c.decode(Double.self)
        self.init(position: p, rotation: r, scale: s)
    }
}

extension ScaledPose3D: CustomStringConvertible {
    public var description: String {
        return "(position: \(position), rotation: \(rotation), scale: \(scale))"
    }
}

extension ScaledPose3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["position": position, "rotation": rotation, "scale": scale])
    }
}

extension ScaledPose3D {
    public static func * (lhs: ScaledPose3D, rhs: Pose3D) -> ScaledPose3D { return lhs.concatenating(rhs) }
    public static func * (lhs: ScaledPose3D, rhs: ScaledPose3D) -> ScaledPose3D { return lhs.concatenating(rhs) }
    public static func * (lhs: Pose3D, rhs: ScaledPose3D) -> ScaledPose3D { return lhs.concatenating(rhs) }
    public static func *= (lhs: inout ScaledPose3D, rhs: ScaledPose3D) { lhs = lhs * rhs }
}

// MARK: - AffineTransform3D

extension AffineTransform3D {
    public init() {
        self.init(matrix: AffineTransform3D._to4x3(ProjectiveTransform3D._identityMatrix))
    }

    public init(_ matrix: simd_double4x3) {
        self.init(matrix: matrix)
    }

    // descarta a última linha
    public init(truncating matrix: simd_double4x4) {
        self.init(matrix: AffineTransform3D._to4x3(matrix))
    }

    public init?(_ matrix: simd_double4x4) {
        guard AffineTransform3D._isAffine(matrix) else { return nil }
        self.init(matrix: AffineTransform3D._to4x3(matrix))
    }

    public init?(matrix: simd_double4x4) {
        self.init(matrix)
    }

    public init?(projectiveTransform transform: ProjectiveTransform3D) {
        self.init(transform.matrix)
    }

    public init(scale: Size3D = Size3D(width: 1.0, height: 1, depth: 1), rotation: Rotation3D = .zero, translation: Size3D) {
        self.init(matrix: AffineTransform3D._to4x3(ProjectiveTransform3D._from(scale: scale.vector, rotation: rotation.vector,
                                                                              translation: translation.vector)))
    }

    public init(scale: Size3D = Size3D(width: 1.0, height: 1, depth: 1), rotation: Rotation3D = .zero, translation: Vector3D = .zero) {
        self.init(matrix: AffineTransform3D._to4x3(ProjectiveTransform3D._from(scale: scale.vector, rotation: rotation.vector,
                                                                              translation: translation.vector)))
    }

    public init(scale: Size3D) {
        self.init(scale: scale, rotation: Rotation3D.identity, translation: Vector3D.zero)
    }

    public init(rotation: Rotation3D) {
        self.init(scale: Size3D.one, rotation: rotation, translation: Vector3D.zero)
    }

    public init(translation: Vector3D) {
        self.init(scale: Size3D.one, rotation: Rotation3D.identity, translation: translation)
    }

    public init(translation: Size3D) {
        self.init(scale: Size3D.one, rotation: Rotation3D.identity, translation: Vector3D(vector: translation.vector))
    }

    public init(shear: AxisWithFactors) {
        self.init(matrix: AffineTransform3D._to4x3(ProjectiveTransform3D._shearMatrix(shear)))
    }

    public init(pose: Pose3D) {
        self.init(matrix: AffineTransform3D._to4x3(pose.matrix))
    }

    public init(scaledPose: ScaledPose3D) {
        self.init(matrix: AffineTransform3D._to4x3(scaledPose.matrix))
    }

    public static var identity: AffineTransform3D {
        return AffineTransform3D()
    }

    public var matrix4x4: simd_double4x4 {
        return _m4
    }

    public var matrix3x3: simd_double3x3 {
        let c = matrix.columns
        return simd_double3x3(columns: (c.0, c.1, c.2))
    }

    public var translation: Vector3D {
        get { return Vector3D(vector: matrix.columns.3) }
        set { matrix.columns.3 = newValue.vector }
    }

    public var offset: Vector3D {
        get { return translation }
        set { translation = newValue }
    }

    public var columns: (Vector3D, Vector3D, Vector3D, Vector3D) {
        let c = matrix.columns
        return (Vector3D(vector: c.0), Vector3D(vector: c.1), Vector3D(vector: c.2), Vector3D(vector: c.3))
    }

    public var isIdentity: Bool {
        return _m4 == ProjectiveTransform3D._identityMatrix
    }

    public var isTranslation: Bool {
        let c = matrix.columns
        return c.0 == SIMD3<Double>(1, 0, 0) && c.1 == SIMD3<Double>(0, 1, 0) && c.2 == SIMD3<Double>(0, 0, 1)
    }

    public var isInvertible: Bool {
        return ProjectiveTransform3D._inverse(_m4) != nil
    }

    // eixos ortogonais entre si (sem cisalhamento)
    public var isRectilinear: Bool {
        let c = matrix.columns
        let t: Double = 1e-9
        return abs(Vector3D._dot(c.0, c.1)) <= t && abs(Vector3D._dot(c.0, c.2)) <= t && abs(Vector3D._dot(c.1, c.2)) <= t
    }

    public var isUniform: Bool {
        return isUniform(overDimensions: .all)
    }

    public func isUniform(overDimensions: Dimension3DSet) -> Bool {
        guard isRectilinear else { return false }
        let c = matrix.columns
        var ls = [Double]()
        if overDimensions.contains(.x) { ls.append(Vector3D._length(c.0)) }
        if overDimensions.contains(.y) { ls.append(Vector3D._length(c.1)) }
        if overDimensions.contains(.z) { ls.append(Vector3D._length(c.2)) }
        guard let f = ls.first else { return true }
        return ls.allSatisfy { abs($0 - f) <= 1e-9 * Swift.max(1, abs(f)) }
    }

    public var scale: Size3D {
        let c = matrix.columns
        return Size3D(width: Vector3D._length(c.0), height: Vector3D._length(c.1), depth: Vector3D._length(c.2))
    }

    public var rotation: Rotation3D? {
        guard isRectilinear else { return nil }
        let s = scale
        guard s.width > 0, s.height > 0, s.depth > 0 else { return nil }
        let c = matrix.columns
        let r0 = c.0 / s.width, r1 = c.1 / s.height, r2 = c.2 / s.depth
        guard Vector3D._dot(Vector3D._cross(r0, r1), r2) > 0 else { return nil }
        return Rotation3D(vector: Rotation3D._fromMatrix(r0, r1, r2))
    }

    public var inverse: AffineTransform3D? {
        guard let inv = ProjectiveTransform3D._inverse(_m4) else { return nil }
        return AffineTransform3D(matrix: AffineTransform3D._to4x3(inv))
    }

    public func inverted() -> AffineTransform3D? {
        return inverse
    }

    // self depois de transform
    public func concatenating(_ transform: AffineTransform3D) -> AffineTransform3D {
        return AffineTransform3D(matrix: AffineTransform3D._to4x3(ProjectiveTransform3D._mulMM(_m4, transform._m4)))
    }

    public func isApproximatelyEqual(to other: AffineTransform3D, tolerance: Double = sqrt(.ulpOfOne)) -> Bool {
        return ProjectiveTransform3D._approx(_m4, other._m4, tolerance)
    }

    internal func _then(_ m: simd_double4x4) -> AffineTransform3D {
        return AffineTransform3D(matrix: AffineTransform3D._to4x3(ProjectiveTransform3D._mulMM(m, _m4)))
    }

    public func sheared(_ shear: AxisWithFactors) -> AffineTransform3D {
        return _then(ProjectiveTransform3D._shearMatrix(shear))
    }

    public func scaledBy(x: Double = 1, y: Double = 1, z: Double = 1) -> AffineTransform3D {
        return _then(ProjectiveTransform3D._from(scale: SIMD3<Double>(x, y, z), rotation: SIMD4<Double>(0, 0, 0, 1), translation: .zero))
    }

    public func scaled(by size: Size3D) -> AffineTransform3D {
        return scaledBy(x: size.width, y: size.height, z: size.depth)
    }

    public func uniformlyScaled(by scale: Double) -> AffineTransform3D {
        return scaledBy(x: scale, y: scale, z: scale)
    }

    public func rotated(by rotation: Rotation3D) -> AffineTransform3D {
        return _then(ProjectiveTransform3D._from(scale: SIMD3<Double>(1, 1, 1), rotation: rotation.vector, translation: .zero))
    }

    public func rotated(by quaternion: simd_quatd) -> AffineTransform3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func translated(by size: Size3D) -> AffineTransform3D {
        var r = self
        r.matrix.columns.3 += size.vector
        return r
    }

    public func translated(by vector: Vector3D) -> AffineTransform3D {
        var r = self
        r.matrix.columns.3 += vector.vector
        return r
    }

    public func flipped(along axis: Axis3D) -> AffineTransform3D {
        return _then(ProjectiveTransform3D._flipMatrix(axis))
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    // a mesma transformação escrita na base de `to` em vez da de `from`
    public func changeBasis(from: AffineTransform3D = .identity, to: AffineTransform3D) -> AffineTransform3D? {
        guard let toInv = to.inverse, let fromInv = from.inverse else { return nil }
        let m = ProjectiveTransform3D._mulMM(ProjectiveTransform3D._mulMM(toInv._m4, from._m4),
                                             ProjectiveTransform3D._mulMM(_m4, ProjectiveTransform3D._mulMM(fromInv._m4, to._m4)))
        return AffineTransform3D(matrix: AffineTransform3D._to4x3(m))
    }
}

extension AffineTransform3D: @unchecked Sendable {}

extension AffineTransform3D: Equatable {
    public static func == (lhs: AffineTransform3D, rhs: AffineTransform3D) -> Bool {
        return lhs._m4 == rhs._m4
    }
}

extension AffineTransform3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        let c = matrix.columns
        for v in [c.0, c.1, c.2, c.3] {
            hasher.combine(v.x)
            hasher.combine(v.y)
            hasher.combine(v.z)
        }
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension AffineTransform3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        let m = matrix.columns
        for v in [m.0, m.1, m.2, m.3] {
            try c.encode(v.x)
            try c.encode(v.y)
            try c.encode(v.z)
        }
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        var cols = [SIMD3<Double>]()
        for _ in 0..<4 {
            let a = try c.decode(Double.self)
            let b = try c.decode(Double.self)
            let d = try c.decode(Double.self)
            cols.append(SIMD3<Double>(a, b, d))
        }
        self.init(matrix: simd_double4x3(columns: (cols[0], cols[1], cols[2], cols[3])))
    }
}

extension AffineTransform3D: CustomStringConvertible {
    public var description: String {
        let c = matrix.columns
        return "(\(c.0), \(c.1), \(c.2), \(c.3))"
    }
}

extension AffineTransform3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["matrix": matrix])
    }
}

extension AffineTransform3D {
    public static func * (lhs: AffineTransform3D, rhs: AffineTransform3D) -> AffineTransform3D { return lhs.concatenating(rhs) }
    public static func *= (lhs: inout AffineTransform3D, rhs: AffineTransform3D) { lhs = lhs * rhs }
}

// MARK: - ProjectiveTransform3D

extension ProjectiveTransform3D {
    public init() {
        self.init(matrix: ProjectiveTransform3D._identityMatrix)
    }

    public init(_ matrix: simd_double4x4) {
        self.init(matrix: matrix)
    }

    public init(_ transform: AffineTransform3D) {
        self.init(matrix: transform._m4)
    }

    public init(scale: Size3D = Size3D(width: 1.0, height: 1, depth: 1), rotation: Rotation3D = .zero, translation: Size3D) {
        self.init(matrix: ProjectiveTransform3D._from(scale: scale.vector, rotation: rotation.vector, translation: translation.vector))
    }

    public init(scale: Size3D = Size3D(width: 1.0, height: 1, depth: 1), rotation: Rotation3D = .zero, translation: Vector3D = .zero) {
        self.init(matrix: ProjectiveTransform3D._from(scale: scale.vector, rotation: rotation.vector, translation: translation.vector))
    }

    public init(scale: Size3D) {
        self.init(scale: scale, rotation: Rotation3D.identity, translation: Vector3D.zero)
    }

    public init(rotation: Rotation3D) {
        self.init(scale: Size3D.one, rotation: rotation, translation: Vector3D.zero)
    }

    public init(translation: Vector3D) {
        self.init(scale: Size3D.one, rotation: Rotation3D.identity, translation: translation)
    }

    public init(translation: Size3D) {
        self.init(scale: Size3D.one, rotation: Rotation3D.identity, translation: Vector3D(vector: translation.vector))
    }

    public init(pose: Pose3D) {
        self.init(matrix: pose.matrix)
    }

    public init(scaledPose: ScaledPose3D) {
        self.init(matrix: scaledPose.matrix)
    }

    public init(shear: AxisWithFactors) {
        self.init(matrix: ProjectiveTransform3D._shearMatrix(shear))
    }

    // perspectiva destra olhando para -z, profundidade em [0, 1] (reverseZ: 1 no plano próximo)
    public init(fovyRadians: Double, aspectRatio: Double, nearZ: Double, farZ: Double, reverseZ: Bool) {
        let ys = 1 / Darwin.tan(fovyRadians / 2)
        let xs = ys / aspectRatio
        let zs: Double
        let zt: Double
        if reverseZ {
            zs = nearZ / (farZ - nearZ)
            zt = farZ * zs
        } else {
            zs = farZ / (nearZ - farZ)
            zt = nearZ * zs
        }
        self.init(matrix: simd_double4x4(columns: (SIMD4<Double>(xs, 0, 0, 0), SIMD4<Double>(0, ys, 0, 0),
                                                   SIMD4<Double>(0, 0, zs, -1), SIMD4<Double>(0, 0, zt, 0))))
    }

    public init(fovyRadians: Double, aspectRatio: Double, nearZ: Double, farZ: Double) {
        self.init(fovyRadians: fovyRadians, aspectRatio: aspectRatio, nearZ: nearZ, farZ: farZ, reverseZ: false)
    }

    public init(fovY: Angle2D, aspectRatio: Double, nearZ: Double, farZ: Double, reverseZ: Bool) {
        self.init(fovyRadians: fovY.radians, aspectRatio: aspectRatio, nearZ: nearZ, farZ: farZ, reverseZ: reverseZ)
    }

    public init(fovY: Angle2D, aspectRatio: Double, nearZ: Double, farZ: Double) {
        self.init(fovyRadians: fovY.radians, aspectRatio: aspectRatio, nearZ: nearZ, farZ: farZ, reverseZ: false)
    }

    // frustum pelas tangentes dos meios-ângulos de cada lado
    public init(leftTangent: Double, rightTangent: Double, topTangent: Double, bottomTangent: Double,
                nearZ: Double, farZ: Double, reverseZ: Bool) {
        let w = rightTangent + leftTangent
        let h = topTangent + bottomTangent
        let xs = 2 / w
        let ys = 2 / h
        let xo = (rightTangent - leftTangent) / w
        let yo = (topTangent - bottomTangent) / h
        let zs: Double
        let zt: Double
        if reverseZ {
            zs = nearZ / (farZ - nearZ)
            zt = farZ * zs
        } else {
            zs = farZ / (nearZ - farZ)
            zt = nearZ * zs
        }
        self.init(matrix: simd_double4x4(columns: (SIMD4<Double>(xs, 0, 0, 0), SIMD4<Double>(0, ys, 0, 0),
                                                   SIMD4<Double>(xo, yo, zs, -1), SIMD4<Double>(0, 0, zt, 0))))
    }

    public static var identity: ProjectiveTransform3D {
        return ProjectiveTransform3D()
    }

    public var translation: Vector3D {
        get {
            let c = matrix.columns.3
            return Vector3D(x: c.x, y: c.y, z: c.z)
        }
        set {
            matrix.columns.3.x = newValue.x
            matrix.columns.3.y = newValue.y
            matrix.columns.3.z = newValue.z
        }
    }

    public var offset: Vector3D {
        get { return translation }
        set { translation = newValue }
    }

    public var isAffine: Bool {
        return AffineTransform3D._isAffine(matrix)
    }

    public var is3DProjection: Bool {
        return !isAffine
    }

    public var isIdentity: Bool {
        return matrix == ProjectiveTransform3D._identityMatrix
    }

    public var isTranslation: Bool {
        let c = matrix.columns
        return c.0 == SIMD4<Double>(1, 0, 0, 0) && c.1 == SIMD4<Double>(0, 1, 0, 0) && c.2 == SIMD4<Double>(0, 0, 1, 0)
            && c.3.w == 1
    }

    public var isInvertible: Bool {
        return ProjectiveTransform3D._inverse(matrix) != nil
    }

    public var isRectilinear: Bool {
        return isAffine && AffineTransform3D(truncating: matrix).isRectilinear
    }

    public var isUniform: Bool {
        return isUniform(overDimensions: .all)
    }

    public func isUniform(overDimensions: Dimension3DSet) -> Bool {
        return isAffine && AffineTransform3D(truncating: matrix).isUniform(overDimensions: overDimensions)
    }

    public var rotation: Rotation3D? {
        guard isAffine else { return nil }
        return AffineTransform3D(truncating: matrix).rotation
    }

    public var scale: Size3D? {
        guard isAffine, isRectilinear else { return nil }
        return AffineTransform3D(truncating: matrix).scale
    }

    public var scaleComponent: Size3D {
        return AffineTransform3D(truncating: matrix).scale
    }

    public var inverse: ProjectiveTransform3D? {
        guard let inv = ProjectiveTransform3D._inverse(matrix) else { return nil }
        return ProjectiveTransform3D(matrix: inv)
    }

    public func inverted() -> ProjectiveTransform3D? {
        return inverse
    }

    public func concatenating(_ transform: ProjectiveTransform3D) -> ProjectiveTransform3D {
        return ProjectiveTransform3D(matrix: ProjectiveTransform3D._mulMM(matrix, transform.matrix))
    }

    public func isApproximatelyEqual(to other: ProjectiveTransform3D, tolerance: Double = sqrt(.ulpOfOne)) -> Bool {
        return ProjectiveTransform3D._approx(matrix, other.matrix, tolerance)
    }

    internal func _then(_ m: simd_double4x4) -> ProjectiveTransform3D {
        return ProjectiveTransform3D(matrix: ProjectiveTransform3D._mulMM(m, matrix))
    }

    public func flipped(along axis: Axis3D) -> ProjectiveTransform3D {
        return _then(ProjectiveTransform3D._flipMatrix(axis))
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    public func scaledBy(x: Double, y: Double, z: Double) -> ProjectiveTransform3D {
        return _then(ProjectiveTransform3D._from(scale: SIMD3<Double>(x, y, z), rotation: SIMD4<Double>(0, 0, 0, 1), translation: .zero))
    }

    public func scaled(by size: Size3D) -> ProjectiveTransform3D {
        return scaledBy(x: size.width, y: size.height, z: size.depth)
    }

    public func uniformlyScaled(by scale: Double) -> ProjectiveTransform3D {
        return scaledBy(x: scale, y: scale, z: scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> ProjectiveTransform3D {
        return _then(ProjectiveTransform3D._shearMatrix(shear))
    }

    public func rotated(by rotation: Rotation3D) -> ProjectiveTransform3D {
        return _then(ProjectiveTransform3D._from(scale: SIMD3<Double>(1, 1, 1), rotation: rotation.vector, translation: .zero))
    }

    public func rotated(by quaternion: simd_quatd) -> ProjectiveTransform3D {
        return rotated(by: Rotation3D(quaternion: quaternion))
    }

    public func translated(by size: Size3D) -> ProjectiveTransform3D {
        return _then(ProjectiveTransform3D._from(scale: SIMD3<Double>(1, 1, 1), rotation: SIMD4<Double>(0, 0, 0, 1),
                                                 translation: size.vector))
    }

    public func translated(by vector: Vector3D) -> ProjectiveTransform3D {
        return _then(ProjectiveTransform3D._from(scale: SIMD3<Double>(1, 1, 1), rotation: SIMD4<Double>(0, 0, 0, 1),
                                                 translation: vector.vector))
    }
}

extension ProjectiveTransform3D: @unchecked Sendable {}

extension ProjectiveTransform3D: Equatable {
    public static func == (lhs: ProjectiveTransform3D, rhs: ProjectiveTransform3D) -> Bool {
        return lhs.matrix == rhs.matrix
    }
}

extension ProjectiveTransform3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        let c = matrix.columns
        for v in [c.0, c.1, c.2, c.3] {
            hasher.combine(v.x)
            hasher.combine(v.y)
            hasher.combine(v.z)
            hasher.combine(v.w)
        }
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension ProjectiveTransform3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        let m = matrix.columns
        for v in [m.0, m.1, m.2, m.3] {
            try c.encode(v.x)
            try c.encode(v.y)
            try c.encode(v.z)
            try c.encode(v.w)
        }
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        var cols = [SIMD4<Double>]()
        for _ in 0..<4 {
            let a = try c.decode(Double.self)
            let b = try c.decode(Double.self)
            let d = try c.decode(Double.self)
            let w = try c.decode(Double.self)
            cols.append(SIMD4<Double>(a, b, d, w))
        }
        self.init(matrix: simd_double4x4(columns: (cols[0], cols[1], cols[2], cols[3])))
    }
}

extension ProjectiveTransform3D: CustomStringConvertible {
    public var description: String {
        let c = matrix.columns
        return "(\(c.0), \(c.1), \(c.2), \(c.3))"
    }
}

extension ProjectiveTransform3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["matrix": matrix])
    }
}

extension ProjectiveTransform3D {
    public static func * (lhs: ProjectiveTransform3D, rhs: ProjectiveTransform3D) -> ProjectiveTransform3D {
        return lhs.concatenating(rhs)
    }

    public static func *= (lhs: inout ProjectiveTransform3D, rhs: ProjectiveTransform3D) {
        lhs = lhs * rhs
    }
}

// MARK: - SphericalCoordinates3D (inclinação a partir de +y, azimute em torno de y a partir de +z para +x)

extension SphericalCoordinates3D {
    public init(radius: Double, inclination: Angle2D, azimuth: Angle2D) {
        self.init(vector: SIMD3<Double>(radius, inclination.radians, azimuth.radians))
    }

    public init(x: Double, y: Double, z: Double) {
        let r = (x * x + y * y + z * z).squareRoot()
        let inc = r == 0 ? 0 : Darwin.acos(Swift.min(Swift.max(y / r, -1), 1))
        self.init(vector: SIMD3<Double>(r, inc, Darwin.atan2(x, z)))
    }

    public init(_ vector: simd_double3) {
        self.init(x: vector.x, y: vector.y, z: vector.z)
    }

    public init(_ point: Point3D) {
        self.init(x: point.x, y: point.y, z: point.z)
    }

    public init(_ vector: Vector3D) {
        self.init(x: vector.x, y: vector.y, z: vector.z)
    }

    @usableFromInline
    internal var _cartesian: SIMD3<Double> {
        let r = radius, i = inclination.radians, a = azimuth.radians
        return SIMD3<Double>(r * Darwin.sin(i) * Darwin.sin(a), r * Darwin.cos(i), r * Darwin.sin(i) * Darwin.cos(a))
    }
}

extension Point3D {
    public init(_ coords: SphericalCoordinates3D) {
        self.init(vector: coords._cartesian)
    }
}

extension Vector3D {
    public init(_ coords: SphericalCoordinates3D) {
        self.init(vector: coords._cartesian)
    }
}

extension SphericalCoordinates3D: @unchecked Sendable {}

extension SphericalCoordinates3D: Equatable {
    public static func == (lhs: SphericalCoordinates3D, rhs: SphericalCoordinates3D) -> Bool {
        return lhs.radius == rhs.radius && lhs.inclination == rhs.inclination && lhs.azimuth == rhs.azimuth
    }
}

extension SphericalCoordinates3D: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(radius)
        hasher.combine(inclination)
        hasher.combine(azimuth)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension SphericalCoordinates3D: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(radius)
        try c.encode(inclination)
        try c.encode(azimuth)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let r = try c.decode(Double.self)
        let i = try c.decode(Angle2D.self)
        let a = try c.decode(Angle2D.self)
        self.init(radius: r, inclination: i, azimuth: a)
    }
}

extension SphericalCoordinates3D: CustomStringConvertible {
    public var description: String {
        return "(radius: \(radius), inclination: \(inclination), azimuth: \(azimuth))"
    }
}

extension SphericalCoordinates3D: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["radius": radius, "inclination": inclination, "azimuth": azimuth])
    }
}

// MARK: - simd

extension SIMD4 where Scalar == Double {
    public init(_ point: Point3D) { self.init(point.x, point.y, point.z, 1) }
    public init(_ vector: Vector3D) { self.init(vector.x, vector.y, vector.z, 0) }
    public init(_ size: Size3D) { self.init(size.width, size.height, size.depth, 0) }
    public init(_ point: SphericalCoordinates3D) { self.init(point.radius, point.inclination.radians, point.azimuth.radians, 0) }
    public init(_ point: Rotation3D) { self.init(point.vector.x, point.vector.y, point.vector.z, point.vector.w) }
    public init(_ point: RotationAxis3D) { self.init(point.vector.x, point.vector.y, point.vector.z, 0) }
}

extension Point3D {
    public init(_ source: simd_packed_double4) { self.init(vector: SIMD3<Double>(source.x, source.y, source.z)) }
}

extension Vector3D {
    public init(_ source: simd_packed_double4) { self.init(vector: SIMD3<Double>(source.x, source.y, source.z)) }
}

extension Size3D {
    public init(_ source: simd_packed_double4) { self.init(vector: SIMD3<Double>(source.x, source.y, source.z)) }
}

extension SphericalCoordinates3D {
    public init(_ source: simd_packed_double4) { self.init(vector: SIMD3<Double>(source.x, source.y, source.z)) }
}

extension Rotation3D {
    public init(_ source: simd_packed_double4) { self.init(vector: SIMD4<Double>(source.x, source.y, source.z, source.w)) }
}

extension RotationAxis3D {
    public init(_ source: simd_packed_double4) { self.init(vector: SIMD3<Double>(source.x, source.y, source.z)) }
}
