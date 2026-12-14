// mOS — overlay Swift do Spatial (onda 7): os tipos de precisão simples. GERADO a partir do SpatialOnda7Double.swift
// (nomes *Float, Float -> Float, simd_float* -> simd_float*, tolerâncias para a precisão do Float). Edite o Float
// e gere este de novo; as conformidades aos protocolos ficam no SpatialOnda7Base.swift.
import Darwin
import simd

// MARK: - aritmética interna

extension Vector3DFloat {
    @usableFromInline
    internal static func _cross(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> SIMD3<Float> {
        return SIMD3<Float>(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x)
    }

    @usableFromInline
    internal static func _dot(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> Float {
        return (a * b).sum()
    }

    @usableFromInline
    internal static func _length(_ a: SIMD3<Float>) -> Float {
        return _dot(a, a).squareRoot()
    }

    @usableFromInline
    internal static func _normalize(_ a: SIMD3<Float>) -> SIMD3<Float> {
        let l = _length(a)
        return l > 0 ? a / l : a
    }

    @usableFromInline
    internal static func _isFinite(_ a: SIMD3<Float>) -> Bool {
        return a.x.isFinite && a.y.isFinite && a.z.isFinite
    }

    @usableFromInline
    internal static func _isNaN(_ a: SIMD3<Float>) -> Bool {
        return a.x.isNaN || a.y.isNaN || a.z.isNaN
    }

    @usableFromInline
    internal static func _approx(_ a: SIMD3<Float>, _ b: SIMD3<Float>, _ tol: Float) -> Bool {
        let d = a - b
        return abs(d.x) <= tol && abs(d.y) <= tol && abs(d.z) <= tol
    }

    // cisalhamento de um vetor: o eixo escolhido soma os fatores vezes a própria coordenada às outras duas
    @usableFromInline
    internal static func _shearVector(_ v: SIMD3<Float>, _ shear: AxisWithFactorsFloat) -> SIMD3<Float> {
        switch shear {
        case .xAxis(let fy, let fz):
            return SIMD3<Float>(v.x, v.y + Float(fy) * v.x, v.z + Float(fz) * v.x)
        case .yAxis(let fx, let fz):
            return SIMD3<Float>(v.x + Float(fx) * v.y, v.y, v.z + Float(fz) * v.y)
        case .zAxis(let fx, let fy):
            return SIMD3<Float>(v.x + Float(fx) * v.z, v.y + Float(fy) * v.z, v.z)
        }
    }
}

extension Rotation3DFloat {
    @usableFromInline
    internal static func _mul(_ a: SIMD4<Float>, _ b: SIMD4<Float>) -> SIMD4<Float> {
        let av = SIMD3<Float>(a.x, a.y, a.z)
        let bv = SIMD3<Float>(b.x, b.y, b.z)
        let w = a.w * b.w - Vector3DFloat._dot(av, bv)
        let v = a.w * bv + b.w * av + Vector3DFloat._cross(av, bv)
        return SIMD4<Float>(v.x, v.y, v.z, w)
    }

    @usableFromInline
    internal static func _conjugate(_ q: SIMD4<Float>) -> SIMD4<Float> {
        return SIMD4<Float>(-q.x, -q.y, -q.z, q.w)
    }

    @usableFromInline
    internal static func _inverse(_ q: SIMD4<Float>) -> SIMD4<Float> {
        let n = (q * q).sum()
        return n > 0 ? _conjugate(q) / n : q
    }

    @usableFromInline
    internal static func _normalize(_ q: SIMD4<Float>) -> SIMD4<Float> {
        let n = (q * q).sum().squareRoot()
        return n > 0 ? q / n : q
    }

    // q v q* para um quatérnio unitário
    @usableFromInline
    internal static func _act(_ q: SIMD4<Float>, _ v: SIMD3<Float>) -> SIMD3<Float> {
        let u = SIMD3<Float>(q.x, q.y, q.z)
        let t = 2 * Vector3DFloat._cross(u, v)
        return v + q.w * t + Vector3DFloat._cross(u, t)
    }

    @usableFromInline
    internal static func _axisAngle(_ axis: SIMD3<Float>, _ angle: Float) -> SIMD4<Float> {
        let n = Vector3DFloat._normalize(axis)
        let s = Darwin.sin(angle / 2)
        return SIMD4<Float>(n.x * s, n.y * s, n.z * s, Darwin.cos(angle / 2))
    }

    // as colunas de uma matriz de rotação (ortonormal) para o quatérnio
    @usableFromInline
    internal static func _fromMatrix(_ c0: SIMD3<Float>, _ c1: SIMD3<Float>, _ c2: SIMD3<Float>) -> SIMD4<Float> {
        let m00 = c0.x, m10 = c0.y, m20 = c0.z
        let m01 = c1.x, m11 = c1.y, m21 = c1.z
        let m02 = c2.x, m12 = c2.y, m22 = c2.z
        let tr = m00 + m11 + m22
        var q: SIMD4<Float>
        if tr > 0 {
            let s = (tr + 1).squareRoot() * 2
            q = SIMD4<Float>((m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, s / 4)
        } else if m00 > m11 && m00 > m22 {
            let s = (1 + m00 - m11 - m22).squareRoot() * 2
            q = SIMD4<Float>(s / 4, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s)
        } else if m11 > m22 {
            let s = (1 + m11 - m00 - m22).squareRoot() * 2
            q = SIMD4<Float>((m01 + m10) / s, s / 4, (m12 + m21) / s, (m02 - m20) / s)
        } else {
            let s = (1 + m22 - m00 - m11).squareRoot() * 2
            q = SIMD4<Float>((m02 + m20) / s, (m12 + m21) / s, s / 4, (m10 - m01) / s)
        }
        return _normalize(q)
    }

    @usableFromInline
    internal static func _columns(_ q: SIMD4<Float>) -> (SIMD3<Float>, SIMD3<Float>, SIMD3<Float>) {
        return (_act(q, SIMD3<Float>(1, 0, 0)), _act(q, SIMD3<Float>(0, 1, 0)), _act(q, SIMD3<Float>(0, 0, 1)))
    }

    // rotação que leva +z a forward e deixa +y o mais perto possível de up
    @usableFromInline
    internal static func _lookRotation(_ forward: SIMD3<Float>, _ up: SIMD3<Float>) -> SIMD4<Float> {
        let f = Vector3DFloat._normalize(forward)
        var r = Vector3DFloat._cross(up, f)
        if Vector3DFloat._length(r) < 1e-6 {
            // up paralelo a forward: qualquer perpendicular serve
            let alt = abs(f.x) < 0.9 ? SIMD3<Float>(1, 0, 0) : SIMD3<Float>(0, 0, 1)
            r = Vector3DFloat._cross(Vector3DFloat._cross(f, alt), f)
        }
        r = Vector3DFloat._normalize(r)
        let u = Vector3DFloat._cross(f, r)
        return _fromMatrix(r, u, f)
    }

    // a menor rotação que leva a direção a até a direção b
    @usableFromInline
    internal static func _between(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> SIMD4<Float> {
        let na = Vector3DFloat._normalize(a)
        let nb = Vector3DFloat._normalize(b)
        let d = Vector3DFloat._dot(na, nb)
        if d < -1 + 1e-6 {
            var axis = Vector3DFloat._cross(SIMD3<Float>(1, 0, 0), na)
            if Vector3DFloat._length(axis) < 1e-6 {
                axis = Vector3DFloat._cross(SIMD3<Float>(0, 1, 0), na)
            }
            return _axisAngle(axis, Float.pi)
        }
        let c = Vector3DFloat._cross(na, nb)
        return _normalize(SIMD4<Float>(c.x, c.y, c.z, 1 + d))
    }
}

extension ProjectiveTransform3DFloat {
    @usableFromInline
    internal static var _identityMatrix: simd_float4x4 {
        return simd_float4x4(columns: (SIMD4<Float>(1, 0, 0, 0), SIMD4<Float>(0, 1, 0, 0),
                                        SIMD4<Float>(0, 0, 1, 0), SIMD4<Float>(0, 0, 0, 1)))
    }

    @usableFromInline
    internal static func _mulMV(_ m: simd_float4x4, _ v: SIMD4<Float>) -> SIMD4<Float> {
        return m.columns.0 * v.x + m.columns.1 * v.y + m.columns.2 * v.z + m.columns.3 * v.w
    }

    @usableFromInline
    internal static func _mulMM(_ a: simd_float4x4, _ b: simd_float4x4) -> simd_float4x4 {
        return simd_float4x4(columns: (_mulMV(a, b.columns.0), _mulMV(a, b.columns.1),
                                        _mulMV(a, b.columns.2), _mulMV(a, b.columns.3)))
    }

    @usableFromInline
    internal static func _column(_ m: simd_float4x4, _ i: Int) -> SIMD4<Float> {
        switch i {
        case 0: return m.columns.0
        case 1: return m.columns.1
        case 2: return m.columns.2
        default: return m.columns.3
        }
    }

    // eliminação de Gauss-Jordan com pivô parcial; nil para matriz singular
    @usableFromInline
    internal static func _inverse(_ m: simd_float4x4) -> simd_float4x4? {
        var a = [[Float]](repeating: [Float](repeating: 0, count: 8), count: 4)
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
        var cols = [SIMD4<Float>](repeating: SIMD4<Float>(), count: 4)
        for c in 0..<4 {
            cols[c] = SIMD4<Float>(a[0][4 + c], a[1][4 + c], a[2][4 + c], a[3][4 + c])
        }
        return simd_float4x4(columns: (cols[0], cols[1], cols[2], cols[3]))
    }

    @usableFromInline
    internal static func _approx(_ a: simd_float4x4, _ b: simd_float4x4, _ tol: Float) -> Bool {
        for i in 0..<4 {
            let d = _column(a, i) - _column(b, i)
            if abs(d.x) > tol || abs(d.y) > tol || abs(d.z) > tol || abs(d.w) > tol {
                return false
            }
        }
        return true
    }

    @usableFromInline
    internal static func _from(scale s: SIMD3<Float>, rotation q: SIMD4<Float>, translation t: SIMD3<Float>) -> simd_float4x4 {
        let (r0, r1, r2) = Rotation3DFloat._columns(q)
        let c0 = r0 * s.x, c1 = r1 * s.y, c2 = r2 * s.z
        return simd_float4x4(columns: (SIMD4<Float>(c0.x, c0.y, c0.z, 0), SIMD4<Float>(c1.x, c1.y, c1.z, 0),
                                        SIMD4<Float>(c2.x, c2.y, c2.z, 0), SIMD4<Float>(t.x, t.y, t.z, 1)))
    }

    @usableFromInline
    internal static func _shearMatrix(_ shear: AxisWithFactorsFloat) -> simd_float4x4 {
        let e0 = Vector3DFloat._shearVector(SIMD3<Float>(1, 0, 0), shear)
        let e1 = Vector3DFloat._shearVector(SIMD3<Float>(0, 1, 0), shear)
        let e2 = Vector3DFloat._shearVector(SIMD3<Float>(0, 0, 1), shear)
        return simd_float4x4(columns: (SIMD4<Float>(e0.x, e0.y, e0.z, 0), SIMD4<Float>(e1.x, e1.y, e1.z, 0),
                                        SIMD4<Float>(e2.x, e2.y, e2.z, 0), SIMD4<Float>(0, 0, 0, 1)))
    }

    @usableFromInline
    internal static func _flipMatrix(_ axis: Axis3D) -> simd_float4x4 {
        let sx: Float = axis.rawValue & 1 != 0 ? -1 : 1
        let sy: Float = axis.rawValue & 2 != 0 ? -1 : 1
        let sz: Float = axis.rawValue & 4 != 0 ? -1 : 1
        return simd_float4x4(columns: (SIMD4<Float>(sx, 0, 0, 0), SIMD4<Float>(0, sy, 0, 0),
                                        SIMD4<Float>(0, 0, sz, 0), SIMD4<Float>(0, 0, 0, 1)))
    }

    // aplica a um ponto (com a divisão perspectiva) e a um vetor (sem a translação)
    @usableFromInline
    internal static func _point(_ m: simd_float4x4, _ p: SIMD3<Float>) -> SIMD3<Float> {
        let r = _mulMV(m, SIMD4<Float>(p.x, p.y, p.z, 1))
        let w = r.w == 0 ? 1 : r.w
        return SIMD3<Float>(r.x, r.y, r.z) / w
    }

    @usableFromInline
    internal static func _vector(_ m: simd_float4x4, _ v: SIMD3<Float>) -> SIMD3<Float> {
        let r = _mulMV(m, SIMD4<Float>(v.x, v.y, v.z, 0))
        return SIMD3<Float>(r.x, r.y, r.z)
    }

    // caixa envolvente dos oito cantos de (origem, tamanho) depois da matriz
    @usableFromInline
    internal static func _box(_ m: simd_float4x4, _ o: SIMD3<Float>, _ s: SIMD3<Float>) -> (SIMD3<Float>, SIMD3<Float>) {
        var lo = SIMD3<Float>(repeating: .infinity)
        var hi = SIMD3<Float>(repeating: -.infinity)
        for i in 0..<8 {
            let c = SIMD3<Float>(o.x + (i & 1 != 0 ? s.x : 0), o.y + (i & 2 != 0 ? s.y : 0), o.z + (i & 4 != 0 ? s.z : 0))
            let p = _point(m, c)
            lo = pointwiseMin(lo, p)
            hi = pointwiseMax(hi, p)
        }
        return (lo, hi)
    }
}

extension AffineTransform3DFloat {
    @usableFromInline
    internal static func _to4x4(_ m: simd_float4x3) -> simd_float4x4 {
        let c = m.columns
        return simd_float4x4(columns: (SIMD4<Float>(c.0.x, c.0.y, c.0.z, 0), SIMD4<Float>(c.1.x, c.1.y, c.1.z, 0),
                                        SIMD4<Float>(c.2.x, c.2.y, c.2.z, 0), SIMD4<Float>(c.3.x, c.3.y, c.3.z, 1)))
    }

    @usableFromInline
    internal static func _to4x3(_ m: simd_float4x4) -> simd_float4x3 {
        let c = m.columns
        return simd_float4x3(columns: (SIMD3<Float>(c.0.x, c.0.y, c.0.z), SIMD3<Float>(c.1.x, c.1.y, c.1.z),
                                        SIMD3<Float>(c.2.x, c.2.y, c.2.z), SIMD3<Float>(c.3.x, c.3.y, c.3.z)))
    }

    @usableFromInline
    internal static func _isAffine(_ m: simd_float4x4) -> Bool {
        let c = m.columns
        return c.0.w == 0 && c.1.w == 0 && c.2.w == 0 && c.3.w == 1
    }

    @usableFromInline
    internal var _m4: simd_float4x4 {
        return AffineTransform3DFloat._to4x4(matrix)
    }
}

// MARK: - Angle2DFloat

extension Angle2DFloat {
    public init<T>(radians: T) where T: BinaryFloatingPoint {
        self.init(radians: Float(radians))
    }

    public init<T>(degrees: T) where T: BinaryFloatingPoint {
        self.init(radians: Float(degrees) * Float.pi / 180)
    }

    public init(degrees: Float) {
        self.init(radians: degrees * Float.pi / 180)
    }

    public var degrees: Float {
        get { return radians * 180 / Float.pi }
        set { radians = newValue * Float.pi / 180 }
    }

    public static var zero: Angle2DFloat {
        return Angle2DFloat(radians: 0)
    }

    public static func radians(_ radians: Float) -> Angle2DFloat {
        return Angle2DFloat(radians: radians)
    }

    public static func degrees(_ degrees: Float) -> Angle2DFloat {
        return Angle2DFloat(radians: degrees * Float.pi / 180)
    }

    // em (-pi, pi]
    public var normalized: Angle2DFloat {
        var r = radians.truncatingRemainder(dividingBy: 2 * Float.pi)
        if r <= -Float.pi {
            r += 2 * Float.pi
        } else if r > Float.pi {
            r -= 2 * Float.pi
        }
        return Angle2DFloat(radians: r)
    }

    public static func acos(_ x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.acos(x)) }
    public static func asin(_ x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.asin(x)) }
    public static func atan(_ x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.atan(x)) }
    public static func acosh(_ x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.acosh(x)) }
    public static func asinh(_ x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.asinh(x)) }
    public static func atanh(_ x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.atanh(x)) }
    public static func atan2(y: Float, x: Float) -> Angle2DFloat { return Angle2DFloat(radians: Darwin.atan2(y, x)) }
}

public func cos(_ angle: Angle2DFloat) -> Float { return Darwin.cos(angle.radians) }
public func sin(_ angle: Angle2DFloat) -> Float { return Darwin.sin(angle.radians) }
public func tan(_ angle: Angle2DFloat) -> Float { return Darwin.tan(angle.radians) }
public func cosh(_ angle: Angle2DFloat) -> Float { return Darwin.cosh(angle.radians) }
public func sinh(_ angle: Angle2DFloat) -> Float { return Darwin.sinh(angle.radians) }
public func tanh(_ angle: Angle2DFloat) -> Float { return Darwin.tanh(angle.radians) }

extension Angle2DFloat: @unchecked Sendable {}

extension Angle2DFloat: Equatable {
    public static func == (lhs: Angle2DFloat, rhs: Angle2DFloat) -> Bool {
        return lhs.radians == rhs.radians
    }
}

extension Angle2DFloat: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(radians)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension Angle2DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(radians)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        self.init(radians: try c.decode(Float.self))
    }
}

extension Angle2DFloat: CustomStringConvertible {
    public var description: String {
        return "(radians: \(radians))"
    }
}

extension Angle2DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["radians": radians])
    }
}

extension Angle2DFloat: Comparable {
    public static func < (lhs: Angle2DFloat, rhs: Angle2DFloat) -> Bool {
        return lhs.radians < rhs.radians
    }
}

extension Angle2DFloat: AdditiveArithmetic {
    prefix public static func - (angle: Angle2DFloat) -> Angle2DFloat { return Angle2DFloat(radians: -angle.radians) }
    prefix public static func + (angle: Angle2DFloat) -> Angle2DFloat { return angle }
    public static func + (lhs: Angle2DFloat, rhs: Angle2DFloat) -> Angle2DFloat { return Angle2DFloat(radians: lhs.radians + rhs.radians) }
    public static func += (lhs: inout Angle2DFloat, rhs: Angle2DFloat) { lhs = lhs + rhs }
    public static func - (lhs: Angle2DFloat, rhs: Angle2DFloat) -> Angle2DFloat { return Angle2DFloat(radians: lhs.radians - rhs.radians) }
    public static func -= (lhs: inout Angle2DFloat, rhs: Angle2DFloat) { lhs = lhs - rhs }
}

// MARK: - RotationAxis3DFloat

extension RotationAxis3DFloat {
    public static var x: RotationAxis3DFloat { return RotationAxis3DFloat(x: 1, y: 0, z: 0) }
    public static var y: RotationAxis3DFloat { return RotationAxis3DFloat(x: 0, y: 1, z: 0) }
    public static var z: RotationAxis3DFloat { return RotationAxis3DFloat(x: 0, y: 0, z: 1) }
    public static var xy: RotationAxis3DFloat { return RotationAxis3DFloat(x: 0.5.squareRoot(), y: 0.5.squareRoot(), z: 0) }
    public static var yz: RotationAxis3DFloat { return RotationAxis3DFloat(x: 0, y: 0.5.squareRoot(), z: 0.5.squareRoot()) }
    public static var xz: RotationAxis3DFloat { return RotationAxis3DFloat(x: 0.5.squareRoot(), y: 0, z: 0.5.squareRoot()) }
    public static var xyz: RotationAxis3DFloat { return RotationAxis3DFloat(x: (1.0 / 3).squareRoot(), y: (1.0 / 3).squareRoot(), z: (1.0 / 3).squareRoot()) }

    public init(x: Float = 0, y: Float = 0, z: Float = 0) {
        self.init(vector: SIMD3<Float>(x, y, z))
    }

    public var x: Float {
        get { return vector.x }
        set { vector.x = newValue }
    }

    public var y: Float {
        get { return vector.y }
        set { vector.y = newValue }
    }

    public var z: Float {
        get { return vector.z }
        set { vector.z = newValue }
    }

    public init(_ xyz: simd_float3) {
        self.init(vector: xyz)
    }

    public init(_ xyz: Vector3DFloat) {
        self.init(vector: xyz.vector)
    }

    public init<T>(x: T, y: T, z: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Float>(Float(x), Float(y), Float(z)))
    }

    public var simd: simd_float3 {
        get { return vector }
        set { vector = newValue }
    }

    public static var zero: RotationAxis3DFloat {
        return RotationAxis3DFloat(vector: .zero)
    }

    public var isZero: Bool {
        return vector == .zero
    }
}

extension RotationAxis3DFloat: @unchecked Sendable {}

extension RotationAxis3DFloat: Equatable {
    public static func == (lhs: RotationAxis3DFloat, rhs: RotationAxis3DFloat) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension RotationAxis3DFloat: Hashable {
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

extension RotationAxis3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(vector.x)
        try c.encode(vector.y)
        try c.encode(vector.z)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Float.self)
        let b = try c.decode(Float.self)
        let d = try c.decode(Float.self)
        self.init(vector: SIMD3<Float>(a, b, d))
    }
}

extension RotationAxis3DFloat: CustomStringConvertible {
    public var description: String {
        return "(x: \(vector.x), y: \(vector.y), z: \(vector.z))"
    }
}

extension RotationAxis3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["x": vector.x, "y": vector.y, "z": vector.z])
    }
}

// MARK: - Point3DFloat

extension Point3DFloat {
    public init(x: Float = 0, y: Float = 0, z: Float = 0) {
        self.init(vector: SIMD3<Float>(x, y, z))
    }

    public init(_ xyz: simd_float3) {
        self.init(vector: xyz)
    }

    public init(_ xyz: Vector3DFloat) {
        self.init(vector: xyz.vector)
    }

    public init(_ size: Size3DFloat) {
        self.init(vector: size.vector)
    }

    public init<T>(x: T, y: T, z: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Float>(Float(x), Float(y), Float(z)))
    }

    public var simd: simd_float3 {
        get { return vector }
        set { vector = newValue }
    }

    // o ponto visto como um volume vazio: a própria posição
    public var origin: Point3DFloat {
        return self
    }

    public static var zero: Point3DFloat { return Point3DFloat(vector: .zero) }
    public static var infinity: Point3DFloat { return Point3DFloat(vector: SIMD3<Float>(repeating: .infinity)) }
    public var isZero: Bool { return vector == .zero }
    public var isFinite: Bool { return Vector3DFloat._isFinite(vector) }
    public var isNaN: Bool { return Vector3DFloat._isNaN(vector) }

    public func distance(to other: Point3DFloat) -> Float {
        return Vector3DFloat._length(other.vector - vector)
    }

    public func clamped(to rect: Rect3DFloat) -> Point3DFloat {
        let s = rect.standardized
        return Point3DFloat(vector: pointwiseMin(pointwiseMax(vector, s.origin.vector), s.origin.vector + s.size.vector))
    }

    public mutating func clamp(to rect: Rect3DFloat) {
        self = clamped(to: rect)
    }

    public func applying(_ transform: AffineTransform3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: ProjectiveTransform3DFloat._point(transform._m4, vector))
    }

    public func applying(_ transform: ProjectiveTransform3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: ProjectiveTransform3DFloat._point(transform.matrix, vector))
    }

    public func unapplying(_ transform: AffineTransform3DFloat) -> Point3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform._m4) else { return Point3DFloat.infinity }
        return Point3DFloat(vector: ProjectiveTransform3DFloat._point(inv, vector))
    }

    public func unapplying(_ transform: ProjectiveTransform3DFloat) -> Point3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform.matrix) else { return Point3DFloat.infinity }
        return Point3DFloat(vector: ProjectiveTransform3DFloat._point(inv, vector))
    }

    public func applying(_ pose: Pose3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(pose.rotation.vector, vector) + pose.position.vector)
    }

    public func unapplying(_ pose: Pose3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(Rotation3DFloat._inverse(pose.rotation.vector), vector - pose.position.vector))
    }

    public func applying(_ scaledPose: ScaledPose3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(scaledPose.rotation.vector, vector * scaledPose.scale) + scaledPose.position.vector)
    }

    public func unapplying(_ pose: ScaledPose3DFloat) -> Point3DFloat {
        let r = Rotation3DFloat._act(Rotation3DFloat._inverse(pose.rotation.vector), vector - pose.position.vector)
        return Point3DFloat(vector: pose.scale == 0 ? SIMD3<Float>(repeating: .infinity) : r / pose.scale)
    }

    public func translated(by size: Size3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: vector + size.vector)
    }

    public func translated(by vector: Vector3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: self.vector + vector.vector)
    }

    public func rotated(by rotation: Rotation3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(rotation.vector, vector))
    }

    public func rotated(by quaternion: simd_quatf) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(quaternion.vector, vector))
    }

    public func rotated(by rotation: Rotation3DFloat, around pivot: Point3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(rotation.vector, vector - pivot.vector) + pivot.vector)
    }

    public func rotated(by quaternion: simd_quatf, around pivot: Point3DFloat) -> Point3DFloat {
        return Point3DFloat(vector: Rotation3DFloat._act(quaternion.vector, vector - pivot.vector) + pivot.vector)
    }

    public func isApproximatelyEqual(to other: Point3DFloat, tolerance: Float = sqrt(.ulpOfOne)) -> Bool {
        return Vector3DFloat._approx(vector, other.vector, tolerance)
    }
}

extension Point3DFloat: @unchecked Sendable {}

extension Point3DFloat: Equatable {
    public static func == (lhs: Point3DFloat, rhs: Point3DFloat) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Point3DFloat: Hashable {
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

extension Point3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(x)
        try c.encode(y)
        try c.encode(z)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Float.self)
        let b = try c.decode(Float.self)
        let d = try c.decode(Float.self)
        self.init(vector: SIMD3<Float>(a, b, d))
    }
}

extension Point3DFloat: CustomStringConvertible {
    public var description: String {
        return "(x: \(x), y: \(y), z: \(z))"
    }
}

extension Point3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["x": x, "y": y, "z": z])
    }
}

extension Point3DFloat {
    public static func + (lhs: Point3DFloat, rhs: Size3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector + rhs.vector) }
    public static func += (lhs: inout Point3DFloat, rhs: Size3DFloat) { lhs = lhs + rhs }
    public static func + (lhs: Size3DFloat, rhs: Point3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector + rhs.vector) }
    public static func - (lhs: Point3DFloat, rhs: Size3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector - rhs.vector) }
    public static func -= (lhs: inout Point3DFloat, rhs: Size3DFloat) { lhs = lhs - rhs }
    public static func - (lhs: Size3DFloat, rhs: Point3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector - rhs.vector) }
    prefix public static func - (point: Point3DFloat) -> Point3DFloat { return Point3DFloat(vector: -point.vector) }
    public static func * (lhs: Float, rhs: Point3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs * rhs.vector) }
    public static func *= (lhs: inout Point3DFloat, rhs: Float) { lhs = lhs * rhs }
    public static func * (lhs: Point3DFloat, rhs: Float) -> Point3DFloat { return Point3DFloat(vector: lhs.vector * rhs) }
    public static func / (lhs: Point3DFloat, rhs: Float) -> Point3DFloat { return Point3DFloat(vector: lhs.vector / rhs) }
    public static func /= (lhs: inout Point3DFloat, rhs: Float) { lhs = lhs / rhs }
    public static func * (lhs: AffineTransform3DFloat, rhs: Point3DFloat) -> Point3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3DFloat, rhs: Point3DFloat) -> Point3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: Pose3DFloat, rhs: Point3DFloat) -> Point3DFloat { return rhs.applying(lhs) }
    public static func - (lhs: Point3DFloat, rhs: Point3DFloat) -> Vector3DFloat { return Vector3DFloat(vector: lhs.vector - rhs.vector) }
    public static func += (lhs: inout Point3DFloat, rhs: Vector3DFloat) { lhs = Point3DFloat(vector: lhs.vector + rhs.vector) }
    public static func -= (lhs: inout Point3DFloat, rhs: Vector3DFloat) { lhs = Point3DFloat(vector: lhs.vector - rhs.vector) }
}

// MARK: - Vector3DFloat

extension Vector3DFloat {
    public static var right: Vector3DFloat { return Vector3DFloat(x: 1, y: 0, z: 0) }
    public static var up: Vector3DFloat { return Vector3DFloat(x: 0, y: 1, z: 0) }
    public static var forward: Vector3DFloat { return Vector3DFloat(x: 0, y: 0, z: 1) }

    public init(x: Float = 0, y: Float = 0, z: Float = 0) {
        self.init(vector: SIMD3<Float>(x, y, z))
    }

    public init(_ xyz: simd_float3) {
        self.init(vector: xyz)
    }

    public init(_ size: Size3DFloat) {
        self.init(vector: size.vector)
    }

    public init(_ point: Point3DFloat) {
        self.init(vector: point.vector)
    }

    public init(_ axis: RotationAxis3DFloat) {
        self.init(vector: axis.vector)
    }

    public init<T>(x: T, y: T, z: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Float>(Float(x), Float(y), Float(z)))
    }

    public var simd: simd_float3 {
        get { return vector }
        set { vector = newValue }
    }

    public static var zero: Vector3DFloat { return Vector3DFloat(vector: .zero) }
    public static var infinity: Vector3DFloat { return Vector3DFloat(vector: SIMD3<Float>(repeating: .infinity)) }
    public var isZero: Bool { return vector == .zero }
    public var isFinite: Bool { return Vector3DFloat._isFinite(vector) }
    public var isNaN: Bool { return Vector3DFloat._isNaN(vector) }

    public func dot(_ other: Vector3DFloat) -> Float {
        return Vector3DFloat._dot(vector, other.vector)
    }

    public func cross(_ other: Vector3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: Vector3DFloat._cross(vector, other.vector))
    }

    public var normalized: Vector3DFloat {
        return Vector3DFloat(vector: Vector3DFloat._normalize(vector))
    }

    public mutating func normalize() {
        self = normalized
    }

    // a projeção deste vetor sobre other
    public func projected(_ other: Vector3DFloat) -> Vector3DFloat {
        let d = Vector3DFloat._dot(other.vector, other.vector)
        if d == 0 {
            return Vector3DFloat.zero
        }
        return Vector3DFloat(vector: other.vector * (Vector3DFloat._dot(vector, other.vector) / d))
    }

    public func reflected(_ normal: Vector3DFloat) -> Vector3DFloat {
        let n = Vector3DFloat._normalize(normal.vector)
        return Vector3DFloat(vector: vector - 2 * Vector3DFloat._dot(vector, n) * n)
    }

    public var length: Float {
        return Vector3DFloat._length(vector)
    }

    public var lengthSquared: Float {
        return Vector3DFloat._dot(vector, vector)
    }

    public func applying(_ transform: AffineTransform3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: ProjectiveTransform3DFloat._vector(transform._m4, vector))
    }

    public func applying(_ transform: ProjectiveTransform3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: ProjectiveTransform3DFloat._vector(transform.matrix, vector))
    }

    public func unapplying(_ transform: AffineTransform3DFloat) -> Vector3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform._m4) else { return Vector3DFloat.infinity }
        return Vector3DFloat(vector: ProjectiveTransform3DFloat._vector(inv, vector))
    }

    public func unapplying(_ transform: ProjectiveTransform3DFloat) -> Vector3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform.matrix) else { return Vector3DFloat.infinity }
        return Vector3DFloat(vector: ProjectiveTransform3DFloat._vector(inv, vector))
    }

    // um vetor não muda com a posição da pose, só com a rotação (e a escala)
    public func applying(_ pose: Pose3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: Rotation3DFloat._act(pose.rotation.vector, vector))
    }

    public func unapplying(_ pose: Pose3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: Rotation3DFloat._act(Rotation3DFloat._inverse(pose.rotation.vector), vector))
    }

    public func applying(_ scaledPose: ScaledPose3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: Rotation3DFloat._act(scaledPose.rotation.vector, vector * scaledPose.scale))
    }

    public func unapplying(_ scaledPose: ScaledPose3DFloat) -> Vector3DFloat {
        let r = Rotation3DFloat._act(Rotation3DFloat._inverse(scaledPose.rotation.vector), vector)
        return Vector3DFloat(vector: scaledPose.scale == 0 ? SIMD3<Float>(repeating: .infinity) : r / scaledPose.scale)
    }

    public func rotated(by rotation: Rotation3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: Rotation3DFloat._act(rotation.vector, vector))
    }

    public func rotated(by quaternion: simd_quatf) -> Vector3DFloat {
        return Vector3DFloat(vector: Rotation3DFloat._act(quaternion.vector, vector))
    }

    public func rotation(to other: Vector3DFloat) -> Rotation3DFloat {
        return Rotation3DFloat(vector: Rotation3DFloat._between(vector, other.vector))
    }

    public func scaledBy(x: Float = 1, y: Float = 1, z: Float = 1) -> Vector3DFloat {
        return Vector3DFloat(vector: vector * SIMD3<Float>(x, y, z))
    }

    public func scaled(by size: Size3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: vector * size.vector)
    }

    public func uniformlyScaled(by scale: Float) -> Vector3DFloat {
        return Vector3DFloat(vector: vector * scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> Vector3DFloat {
        return Vector3DFloat(vector: Vector3DFloat._shearVector(vector, AxisWithFactorsFloat(shear)))
    }

    public static func lerp(from: Vector3DFloat, to: Vector3DFloat, t: Vector3DFloat) -> Vector3DFloat {
        return Vector3DFloat(vector: from.vector + (to.vector - from.vector) * t.vector)
    }

    public static func smoothstep(edge0: Vector3DFloat, edge1: Vector3DFloat, x: Vector3DFloat) -> Vector3DFloat {
        var r = SIMD3<Float>()
        for i in 0..<3 {
            let d = edge1.vector[i] - edge0.vector[i]
            var t = d == 0 ? (x.vector[i] < edge0.vector[i] ? 0 : 1) : (x.vector[i] - edge0.vector[i]) / d
            t = Swift.min(Swift.max(t, 0), 1)
            r[i] = t * t * (3 - 2 * t)
        }
        return Vector3DFloat(vector: r)
    }
}

extension Vector3DFloat: @unchecked Sendable {}

extension Vector3DFloat: Equatable {
    public static func == (lhs: Vector3DFloat, rhs: Vector3DFloat) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Vector3DFloat: Hashable {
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

extension Vector3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(x)
        try c.encode(y)
        try c.encode(z)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Float.self)
        let b = try c.decode(Float.self)
        let d = try c.decode(Float.self)
        self.init(vector: SIMD3<Float>(a, b, d))
    }
}

extension Vector3DFloat: CustomStringConvertible {
    public var description: String {
        return "(x: \(x), y: \(y), z: \(z))"
    }
}

extension Vector3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["x": x, "y": y, "z": z])
    }
}

extension Vector3DFloat: AdditiveArithmetic {}

extension Vector3DFloat {
    public static func + (lhs: Point3DFloat, rhs: Vector3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector + rhs.vector) }
    public static func + (lhs: Vector3DFloat, rhs: Point3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector + rhs.vector) }
    public static func - (lhs: Point3DFloat, rhs: Vector3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector - rhs.vector) }
    public static func - (lhs: Vector3DFloat, rhs: Point3DFloat) -> Point3DFloat { return Point3DFloat(vector: lhs.vector - rhs.vector) }
    prefix public static func - (vector: Vector3DFloat) -> Vector3DFloat { return Vector3DFloat(vector: -vector.vector) }
    public static func + (lhs: Vector3DFloat, rhs: Vector3DFloat) -> Vector3DFloat { return Vector3DFloat(vector: lhs.vector + rhs.vector) }
    public static func += (lhs: inout Vector3DFloat, rhs: Vector3DFloat) { lhs = lhs + rhs }
    public static func - (lhs: Vector3DFloat, rhs: Vector3DFloat) -> Vector3DFloat { return Vector3DFloat(vector: lhs.vector - rhs.vector) }
    public static func -= (lhs: inout Vector3DFloat, rhs: Vector3DFloat) { lhs = lhs - rhs }
    public static func * (lhs: Float, rhs: Vector3DFloat) -> Vector3DFloat { return Vector3DFloat(vector: lhs * rhs.vector) }
    public static func * (lhs: Vector3DFloat, rhs: Float) -> Vector3DFloat { return Vector3DFloat(vector: lhs.vector * rhs) }
    public static func *= (lhs: inout Vector3DFloat, rhs: Float) { lhs = lhs * rhs }
    public static func / (lhs: Vector3DFloat, rhs: Float) -> Vector3DFloat { return Vector3DFloat(vector: lhs.vector / rhs) }
    public static func /= (lhs: inout Vector3DFloat, rhs: Float) { lhs = lhs / rhs }
    public static func * (lhs: AffineTransform3DFloat, rhs: Vector3DFloat) -> Vector3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3DFloat, rhs: Vector3DFloat) -> Vector3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: Pose3DFloat, rhs: Vector3DFloat) -> Vector3DFloat { return rhs.applying(lhs) }
    public static func + (lhs: Size3DFloat, rhs: Vector3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs.vector + rhs.vector) }
    public static func + (lhs: Vector3DFloat, rhs: Size3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs.vector + rhs.vector) }
    public static func - (lhs: Size3DFloat, rhs: Vector3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs.vector - rhs.vector) }
    public static func - (lhs: Vector3DFloat, rhs: Size3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs.vector - rhs.vector) }
}

// MARK: - Size3DFloat

extension Size3DFloat {
    public static var one: Size3DFloat { return Size3DFloat(width: 1, height: 1, depth: 1) }

    public init(width: Float = 0, height: Float = 0, depth: Float = 0) {
        self.init(vector: SIMD3<Float>(width, height, depth))
    }

    public init(_ xyz: simd_float3) {
        self.init(vector: xyz)
    }

    public init(_ point: Point3DFloat) {
        self.init(vector: point.vector)
    }

    public init(_ xyz: Vector3DFloat) {
        self.init(vector: xyz.vector)
    }

    public init<T>(width: T, height: T, depth: T) where T: BinaryFloatingPoint {
        self.init(vector: SIMD3<Float>(Float(width), Float(height), Float(depth)))
    }

    public var simd: simd_float3 {
        get { return vector }
        set { vector = newValue }
    }

    public static var zero: Size3DFloat { return Size3DFloat(vector: .zero) }
    public static var infinity: Size3DFloat { return Size3DFloat(vector: SIMD3<Float>(repeating: .infinity)) }
    public var isZero: Bool { return vector == .zero }
    public var isFinite: Bool { return Vector3DFloat._isFinite(vector) }
    public var isNaN: Bool { return Vector3DFloat._isNaN(vector) }

    public var size: Size3DFloat {
        return self
    }

    // o tamanho da caixa envolvente da caixa (0, tamanho) transformada
    public func applying(_ transform: AffineTransform3DFloat) -> Size3DFloat {
        let (lo, hi) = ProjectiveTransform3DFloat._box(transform._m4, .zero, vector)
        return Size3DFloat(vector: hi - lo)
    }

    public func applying(_ transform: ProjectiveTransform3DFloat) -> Size3DFloat {
        let (lo, hi) = ProjectiveTransform3DFloat._box(transform.matrix, .zero, vector)
        return Size3DFloat(vector: hi - lo)
    }

    public func unapplying(_ transform: AffineTransform3DFloat) -> Size3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform._m4) else { return Size3DFloat.infinity }
        let (lo, hi) = ProjectiveTransform3DFloat._box(inv, .zero, vector)
        return Size3DFloat(vector: hi - lo)
    }

    public func unapplying(_ transform: ProjectiveTransform3DFloat) -> Size3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform.matrix) else { return Size3DFloat.infinity }
        let (lo, hi) = ProjectiveTransform3DFloat._box(inv, .zero, vector)
        return Size3DFloat(vector: hi - lo)
    }

    public func applying(_ pose: Pose3DFloat) -> Size3DFloat {
        return rotated(by: pose.rotation)
    }

    public func unapplying(_ pose: Pose3DFloat) -> Size3DFloat {
        return rotated(by: pose.rotation.inverse)
    }

    public func applying(_ scaledPose: ScaledPose3DFloat) -> Size3DFloat {
        return rotated(by: scaledPose.rotation).uniformlyScaled(by: abs(scaledPose.scale))
    }

    public func unapplying(_ scaledPose: ScaledPose3DFloat) -> Size3DFloat {
        let s = abs(scaledPose.scale)
        return rotated(by: scaledPose.rotation.inverse).uniformlyScaled(by: s == 0 ? .infinity : 1 / s)
    }

    public func rotated(by rotation: Rotation3DFloat) -> Size3DFloat {
        return applying(ProjectiveTransform3DFloat(rotation: rotation))
    }

    public func rotated(by quaternion: simd_quatf) -> Size3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func scaledBy(x: Float = 1, y: Float = 1, z: Float = 1) -> Size3DFloat {
        return Size3DFloat(vector: vector * SIMD3<Float>(x, y, z))
    }

    public func scaled(by size: Size3DFloat) -> Size3DFloat {
        return Size3DFloat(vector: vector * size.vector)
    }

    public func uniformlyScaled(by scale: Float) -> Size3DFloat {
        return Size3DFloat(vector: vector * scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> Size3DFloat {
        let (lo, hi) = ProjectiveTransform3DFloat._box(ProjectiveTransform3DFloat._shearMatrix(AxisWithFactorsFloat(shear)), .zero, vector)
        return Size3DFloat(vector: hi - lo)
    }

    // o tamanho como a caixa (0, tamanho)
    public func contains(_ other: Size3DFloat) -> Bool {
        return Rect3DFloat(origin: Point3DFloat.zero, size: self).contains(Rect3DFloat(origin: Point3DFloat.zero, size: other))
    }

    public func contains(point: Point3DFloat) -> Bool {
        return Rect3DFloat(origin: Point3DFloat.zero, size: self).contains(point: point)
    }

    public func union(_ other: Size3DFloat) -> Size3DFloat {
        return Size3DFloat(vector: pointwiseMax(vector, other.vector))
    }

    public func intersection(_ other: Size3DFloat) -> Size3DFloat? {
        let r = pointwiseMin(vector, other.vector)
        if r.x < 0 || r.y < 0 || r.z < 0 {
            return nil
        }
        return Size3DFloat(vector: r)
    }

    public func contains(anyOf points: [Point3DFloat]) -> Bool {
        return points.contains { contains(point: $0) }
    }

    public func containsAny(of points: [Point3DFloat]) -> Bool {
        return contains(anyOf: points)
    }
}

extension Size3DFloat: @unchecked Sendable {}

extension Size3DFloat: Equatable {
    public static func == (lhs: Size3DFloat, rhs: Size3DFloat) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Size3DFloat: Hashable {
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

extension Size3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(width)
        try c.encode(height)
        try c.encode(depth)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Float.self)
        let b = try c.decode(Float.self)
        let d = try c.decode(Float.self)
        self.init(vector: SIMD3<Float>(a, b, d))
    }
}

extension Size3DFloat: CustomStringConvertible {
    public var description: String {
        return "(width: \(width), height: \(height), depth: \(depth))"
    }
}

extension Size3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["width": width, "height": height, "depth": depth])
    }
}

extension Size3DFloat: AdditiveArithmetic {}

extension Size3DFloat {
    prefix public static func - (size: Size3DFloat) -> Size3DFloat { return Size3DFloat(vector: -size.vector) }
    public static func + (lhs: Size3DFloat, rhs: Size3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs.vector + rhs.vector) }
    public static func += (lhs: inout Size3DFloat, rhs: Size3DFloat) { lhs = lhs + rhs }
    public static func - (lhs: Size3DFloat, rhs: Size3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs.vector - rhs.vector) }
    public static func -= (lhs: inout Size3DFloat, rhs: Size3DFloat) { lhs = lhs - rhs }
    public static func * (lhs: Float, rhs: Size3DFloat) -> Size3DFloat { return Size3DFloat(vector: lhs * rhs.vector) }
    public static func * (lhs: Size3DFloat, rhs: Float) -> Size3DFloat { return Size3DFloat(vector: lhs.vector * rhs) }
    public static func *= (lhs: inout Size3DFloat, rhs: Float) { lhs = lhs * rhs }
    public static func / (lhs: Size3DFloat, rhs: Float) -> Size3DFloat { return Size3DFloat(vector: lhs.vector / rhs) }
    public static func /= (lhs: inout Size3DFloat, rhs: Float) { lhs = lhs / rhs }
    public static func * (lhs: AffineTransform3DFloat, rhs: Size3DFloat) -> Size3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3DFloat, rhs: Size3DFloat) -> Size3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: Pose3DFloat, rhs: Size3DFloat) -> Size3DFloat { return rhs.applying(lhs) }
    public static func += (lhs: inout Size3DFloat, rhs: Vector3DFloat) { lhs = Size3DFloat(vector: lhs.vector + rhs.vector) }
    public static func -= (lhs: inout Size3DFloat, rhs: Vector3DFloat) { lhs = Size3DFloat(vector: lhs.vector - rhs.vector) }
}

// MARK: - Rect3DFloat

extension Rect3DFloat {
    public init(origin: simd_float3 = .zero, size: simd_float3) {
        self.init(origin: Point3DFloat(vector: origin), size: Size3DFloat(vector: size))
    }

    public init(origin: Vector3DFloat = .zero, size: Vector3DFloat) {
        self.init(origin: Point3DFloat(vector: origin.vector), size: Size3DFloat(vector: size.vector))
    }

    public init(center: simd_float3 = .zero, size: simd_float3) {
        self.init(origin: Point3DFloat(vector: center - size / 2), size: Size3DFloat(vector: size))
    }

    public init(center: Vector3DFloat = .zero, size: Vector3DFloat) {
        self.init(origin: Point3DFloat(vector: center.vector - size.vector / 2), size: Size3DFloat(vector: size.vector))
    }

    public init(center: Point3DFloat, size: Size3DFloat) {
        self.init(origin: Point3DFloat(vector: center.vector - size.vector / 2), size: size)
    }

    // a menor caixa que contém os pontos (vazio: zero)
    public init(points: [Point3DFloat]) {
        guard let first = points.first else {
            self.init(origin: Point3DFloat.zero, size: Size3DFloat.zero)
            return
        }
        var lo = first.vector
        var hi = first.vector
        for p in points.dropFirst() {
            lo = pointwiseMin(lo, p.vector)
            hi = pointwiseMax(hi, p.vector)
        }
        self.init(origin: Point3DFloat(vector: lo), size: Size3DFloat(vector: hi - lo))
    }

    public static var zero: Rect3DFloat { return Rect3DFloat(origin: Point3DFloat.zero, size: Size3DFloat.zero) }
    public static var infinity: Rect3DFloat {
        return Rect3DFloat(origin: Point3DFloat(vector: SIMD3<Float>(repeating: -.infinity)), size: Size3DFloat.infinity)
    }
    public var isZero: Bool { return origin.isZero && size.isZero }
    public var isFinite: Bool { return origin.isFinite && size.isFinite }
    public var isNaN: Bool { return origin.isNaN || size.isNaN }
    public var isEmpty: Bool { return size.width == 0 || size.height == 0 || size.depth == 0 }

    // a mesma caixa com tamanho não negativo
    public var standardized: Rect3DFloat {
        let a = origin.vector
        let b = origin.vector + size.vector
        return Rect3DFloat(origin: Point3DFloat(vector: pointwiseMin(a, b)), size: Size3DFloat(vector: abs(size.vector)))
    }

    public var min: Point3DFloat { return standardized.origin }
    public var max: Point3DFloat { let s = standardized; return Point3DFloat(vector: s.origin.vector + s.size.vector) }
    public var center: Point3DFloat { return Point3DFloat(vector: origin.vector + size.vector / 2) }

    public var integral: Rect3DFloat {
        let s = standardized
        let lo = s.origin.vector.rounded(.down)
        let hi = (s.origin.vector + s.size.vector).rounded(.up)
        return Rect3DFloat(origin: Point3DFloat(vector: lo), size: Size3DFloat(vector: hi - lo))
    }

    public var minX: Float { return min.x }
    public var minY: Float { return min.y }
    public var minZ: Float { return min.z }
    public var midX: Float { return center.x }
    public var midY: Float { return center.y }
    public var midZ: Float { return center.z }
    public var maxX: Float { return max.x }
    public var maxY: Float { return max.y }
    public var maxZ: Float { return max.z }

    public var cornerPoints: [Point3DFloat] {
        let o = origin.vector
        let s = size.vector
        return (0..<8).map { i in
            Point3DFloat(vector: SIMD3<Float>(o.x + (i & 1 != 0 ? s.x : 0), o.y + (i & 2 != 0 ? s.y : 0),
                                          o.z + (i & 4 != 0 ? s.z : 0)))
        }
    }

    public func contains(_ other: Rect3DFloat) -> Bool {
        let a = standardized
        let b = other.standardized
        let alo = a.origin.vector, ahi = a.origin.vector + a.size.vector
        let blo = b.origin.vector, bhi = b.origin.vector + b.size.vector
        return blo.x >= alo.x && blo.y >= alo.y && blo.z >= alo.z && bhi.x <= ahi.x && bhi.y <= ahi.y && bhi.z <= ahi.z
    }

    public func contains(point: Point3DFloat) -> Bool {
        let a = standardized
        let lo = a.origin.vector, hi = a.origin.vector + a.size.vector
        let p = point.vector
        return p.x >= lo.x && p.y >= lo.y && p.z >= lo.z && p.x <= hi.x && p.y <= hi.y && p.z <= hi.z
    }

    public func contains(anyOf points: [Point3DFloat]) -> Bool {
        return points.contains { contains(point: $0) }
    }

    public func containsAny(of points: [Point3DFloat]) -> Bool {
        return contains(anyOf: points)
    }

    public func union(_ other: Rect3DFloat) -> Rect3DFloat {
        let a = standardized
        let b = other.standardized
        let lo = pointwiseMin(a.origin.vector, b.origin.vector)
        let hi = pointwiseMax(a.origin.vector + a.size.vector, b.origin.vector + b.size.vector)
        return Rect3DFloat(origin: Point3DFloat(vector: lo), size: Size3DFloat(vector: hi - lo))
    }

    public func intersection(_ other: Rect3DFloat) -> Rect3DFloat? {
        let a = standardized
        let b = other.standardized
        let lo = pointwiseMax(a.origin.vector, b.origin.vector)
        let hi = pointwiseMin(a.origin.vector + a.size.vector, b.origin.vector + b.size.vector)
        if hi.x < lo.x || hi.y < lo.y || hi.z < lo.z {
            return nil
        }
        return Rect3DFloat(origin: Point3DFloat(vector: lo), size: Size3DFloat(vector: hi - lo))
    }

    public func intersects(_ other: Rect3DFloat) -> Bool {
        return intersection(other) != nil
    }

    // encolhe (valores positivos) ou cresce cada face
    public func inset(by dXYZ: Size3DFloat) -> Rect3DFloat {
        let s = standardized
        return Rect3DFloat(origin: Point3DFloat(vector: s.origin.vector + dXYZ.vector),
                      size: Size3DFloat(vector: s.size.vector - 2 * dXYZ.vector))
    }

    public mutating func formInset(by dXYZ: Size3DFloat) {
        self = inset(by: dXYZ)
    }

    public func distance(to other: Rect3DFloat) -> Float {
        return center.distance(to: other.center)
    }

    public func rotation(to other: Rect3DFloat) -> Rotation3DFloat {
        return Vector3DFloat(vector: center.vector).rotation(to: Vector3DFloat(vector: other.center.vector))
    }

    public func translated(by size: Size3DFloat) -> Rect3DFloat {
        return Rect3DFloat(origin: Point3DFloat(vector: origin.vector + size.vector), size: self.size)
    }

    public func translated(by vector: Vector3DFloat) -> Rect3DFloat {
        return Rect3DFloat(origin: Point3DFloat(vector: origin.vector + vector.vector), size: size)
    }

    internal func _boxed(_ m: simd_float4x4) -> Rect3DFloat {
        let (lo, hi) = ProjectiveTransform3DFloat._box(m, origin.vector, size.vector)
        return Rect3DFloat(origin: Point3DFloat(vector: lo), size: Size3DFloat(vector: hi - lo))
    }

    public func applying(_ transform: AffineTransform3DFloat) -> Rect3DFloat {
        return _boxed(transform._m4)
    }

    public func applying(_ transform: ProjectiveTransform3DFloat) -> Rect3DFloat {
        return _boxed(transform.matrix)
    }

    public func unapplying(_ transform: AffineTransform3DFloat) -> Rect3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform._m4) else { return Rect3DFloat.infinity }
        return _boxed(inv)
    }

    public func unapplying(_ transform: ProjectiveTransform3DFloat) -> Rect3DFloat {
        guard let inv = ProjectiveTransform3DFloat._inverse(transform.matrix) else { return Rect3DFloat.infinity }
        return _boxed(inv)
    }

    public func applying(_ pose: Pose3DFloat) -> Rect3DFloat {
        return _boxed(ProjectiveTransform3DFloat(pose: pose).matrix)
    }

    public func unapplying(_ pose: Pose3DFloat) -> Rect3DFloat {
        return _boxed(ProjectiveTransform3DFloat(pose: pose.inverse).matrix)
    }

    public func applying(_ scaledPose: ScaledPose3DFloat) -> Rect3DFloat {
        return _boxed(ProjectiveTransform3DFloat(scaledPose: scaledPose).matrix)
    }

    public func unapplying(_ scaledPose: ScaledPose3DFloat) -> Rect3DFloat {
        return _boxed(ProjectiveTransform3DFloat(scaledPose: scaledPose.inverse).matrix)
    }

    public func rotated(by rotation: Rotation3DFloat) -> Rect3DFloat {
        return _boxed(ProjectiveTransform3DFloat(rotation: rotation).matrix)
    }

    public func rotated(by quaternion: simd_quatf) -> Rect3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func rotated(by rotation: Rotation3DFloat, around pivot: Point3DFloat) -> Rect3DFloat {
        return translated(by: Vector3DFloat(vector: -pivot.vector)).rotated(by: rotation)
            .translated(by: Vector3DFloat(vector: pivot.vector))
    }

    public func scaledBy(x: Float = 1, y: Float = 1, z: Float = 1) -> Rect3DFloat {
        return standardized._boxed(ProjectiveTransform3DFloat(scale: Size3DFloat(width: x, height: y, depth: z)).matrix)
    }

    public func scaled(by size: Size3DFloat) -> Rect3DFloat {
        return scaledBy(x: size.width, y: size.height, z: size.depth)
    }

    public func uniformlyScaled(by scale: Float) -> Rect3DFloat {
        return scaledBy(x: scale, y: scale, z: scale)
    }

    public func sheared(_ shear: AxisWithFactors) -> Rect3DFloat {
        return _boxed(ProjectiveTransform3DFloat._shearMatrix(AxisWithFactorsFloat(shear)))
    }
}

extension Rect3DFloat: @unchecked Sendable {}

extension Rect3DFloat: Equatable {
    public static func == (lhs: Rect3DFloat, rhs: Rect3DFloat) -> Bool {
        return lhs.origin == rhs.origin && lhs.size == rhs.size
    }
}

extension Rect3DFloat: Hashable {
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

extension Rect3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(origin)
        try c.encode(size)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let o = try c.decode(Point3DFloat.self)
        let s = try c.decode(Size3DFloat.self)
        self.init(origin: o, size: s)
    }
}

extension Rect3DFloat: CustomStringConvertible {
    public var description: String {
        return "(origin: \(origin), size: \(size))"
    }
}

extension Rect3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["origin": origin, "size": size])
    }
}

extension Rect3DFloat {
    public static func * (lhs: AffineTransform3DFloat, rhs: Rect3DFloat) -> Rect3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: ProjectiveTransform3DFloat, rhs: Rect3DFloat) -> Rect3DFloat { return rhs.applying(lhs) }
    public static func * (lhs: Pose3DFloat, rhs: Rect3DFloat) -> Rect3DFloat { return rhs.applying(lhs) }
}

// MARK: - Ray3DFloat

extension Ray3DFloat {
    public init(origin: Point3DFloat = .zero, direction: Vector3DFloat) {
        self.init()
        self.origin = origin
        self.direction = direction
    }

    public init(origin: simd_float3 = .zero, direction: simd_float3) {
        self.init()
        self.origin = Point3DFloat(vector: origin)
        self.direction = Vector3DFloat(vector: direction)
    }

    public static var zero: Ray3DFloat { return Ray3DFloat(origin: Point3DFloat.zero, direction: Vector3DFloat.zero) }
    public static var infinity: Ray3DFloat { return Ray3DFloat(origin: Point3DFloat.infinity, direction: Vector3DFloat.infinity) }
    public var isNaN: Bool { return origin.isNaN || direction.isNaN }
    public var isFinite: Bool { return origin.isFinite && direction.isFinite }
    public var isZero: Bool { return origin.isZero && direction.isZero }

    // método das placas (slabs): o raio parte da origem e só vale t >= 0
    public func intersects(_ rect: Rect3DFloat) -> Bool {
        let r = rect.standardized
        let lo = r.origin.vector, hi = r.origin.vector + r.size.vector
        let o = origin.vector, d = direction.vector
        var tmin: Float = 0
        var tmax = Float.infinity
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

    public func intersects(sphereOrigin: Point3DFloat, sphereRadius: Float) -> Bool {
        let d = Vector3DFloat._normalize(direction.vector)
        let oc = sphereOrigin.vector - origin.vector
        let t = Swift.max(Vector3DFloat._dot(oc, d), 0)
        let closest = origin.vector + d * t
        return Vector3DFloat._length(sphereOrigin.vector - closest) <= sphereRadius
    }

    public func applying(_ pose: Pose3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.applying(pose), direction: direction.applying(pose))
    }

    public mutating func apply(_ pose: Pose3DFloat) {
        self = applying(pose)
    }

    public func unapplying(_ pose: Pose3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.unapplying(pose), direction: direction.unapplying(pose))
    }

    public func applying(_ scaledPose: ScaledPose3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.applying(scaledPose), direction: direction.applying(scaledPose))
    }

    public func unapplying(_ scaledPose: ScaledPose3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.unapplying(scaledPose), direction: direction.unapplying(scaledPose))
    }

    public func applying(_ transform: AffineTransform3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.applying(transform), direction: direction.applying(transform))
    }

    public func unapplying(_ transform: AffineTransform3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.unapplying(transform), direction: direction.unapplying(transform))
    }

    public func applying(_ transform: ProjectiveTransform3DFloat) -> Ray3DFloat {
        let o = origin.applying(transform)
        let p = Point3DFloat(vector: origin.vector + direction.vector).applying(transform)
        return Ray3DFloat(origin: o, direction: Vector3DFloat(vector: p.vector - o.vector))
    }

    public func unapplying(_ transform: ProjectiveTransform3DFloat) -> Ray3DFloat {
        let o = origin.unapplying(transform)
        let p = Point3DFloat(vector: origin.vector + direction.vector).unapplying(transform)
        return Ray3DFloat(origin: o, direction: Vector3DFloat(vector: p.vector - o.vector))
    }

    public func rotated(by rotation: Rotation3DFloat, around pivot: Point3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.rotated(by: rotation, around: pivot), direction: direction.rotated(by: rotation))
    }

    public func rotated(by quaternion: simd_quatf, around pivot: Point3DFloat) -> Ray3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion), around: pivot)
    }

    public func rotated(by rotation: Rotation3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.rotated(by: rotation), direction: direction.rotated(by: rotation))
    }

    public func rotated(by quaternion: simd_quatf) -> Ray3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func translated(by size: Size3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.translated(by: size), direction: direction)
    }

    public func translated(by vector: Vector3DFloat) -> Ray3DFloat {
        return Ray3DFloat(origin: origin.translated(by: vector), direction: direction)
    }
}

extension Ray3DFloat: @unchecked Sendable {}

extension Ray3DFloat: Equatable {
    public static func == (lhs: Ray3DFloat, rhs: Ray3DFloat) -> Bool {
        return lhs.origin == rhs.origin && lhs.direction == rhs.direction
    }
}

extension Ray3DFloat: Hashable {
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

extension Ray3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(origin)
        try c.encode(direction)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let o = try c.decode(Point3DFloat.self)
        let d = try c.decode(Vector3DFloat.self)
        self.init(origin: o, direction: d)
    }
}

extension Ray3DFloat: CustomStringConvertible {
    public var description: String {
        return "(origin: \(origin), direction: \(direction))"
    }
}

extension Ray3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["origin": origin, "direction": direction])
    }
}

extension Ray3DFloat {
    public static func * (lhs: Pose3DFloat, rhs: Ray3DFloat) -> Ray3DFloat { return rhs.applying(lhs) }
}

// MARK: - Rotation3DFloat

extension Rotation3DFloat {
    internal init(vector q: SIMD4<Float>) {
        self.init(quaternion: simd_quatf(vector: q))
    }

    public init() {
        self.init(vector: SIMD4<Float>(0, 0, 0, 1))
    }

    public init(_ quaternion: simd_quatf) {
        self.init(vector: quaternion.vector)
    }

    public init(angle: Angle2DFloat, axis: RotationAxis3DFloat) {
        self.init(vector: Rotation3DFloat._axisAngle(axis.vector, angle.radians))
    }

    public init(axis: RotationAxis3DFloat, angle: Angle2DFloat) {
        self.init(vector: Rotation3DFloat._axisAngle(axis.vector, angle.radians))
    }

    public init(eulerAngles: EulerAnglesFloat) {
        let a = eulerAngles.angles
        let qx = Rotation3DFloat._axisAngle(SIMD3<Float>(1, 0, 0), a.x)
        let qy = Rotation3DFloat._axisAngle(SIMD3<Float>(0, 1, 0), a.y)
        let qz = Rotation3DFloat._axisAngle(SIMD3<Float>(0, 0, 1), a.z)
        switch eulerAngles.order.rawValue {
        case 0x0002:
            // z, depois x, depois y em torno dos eixos do mundo
            self.init(vector: Rotation3DFloat._mul(qy, Rotation3DFloat._mul(qx, qz)))
        default:
            // x, depois y, depois z em torno dos eixos do mundo
            self.init(vector: Rotation3DFloat._mul(qz, Rotation3DFloat._mul(qy, qx)))
        }
    }

    public func eulerAngles(order: __SPEulerAngleOrder) -> EulerAnglesFloat {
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
            return EulerAnglesFloat(angles: SIMD3<Float>(b, c, a), order: order)
        }
        return EulerAnglesFloat(angles: SIMD3<Float>(a, b, c), order: order)
    }

    public init(forward: Vector3DFloat, up: Vector3DFloat) {
        self.init(vector: Rotation3DFloat._lookRotation(forward.vector, up.vector))
    }

    public init(forward: Vector3DFloat) {
        self.init(vector: Rotation3DFloat._lookRotation(forward.vector, SIMD3<Float>(0, 1, 0)))
    }

    public init(position: Point3DFloat = Point3DFloat(x: 0, y: 0, z: 0), target: Point3DFloat, up: Vector3DFloat = Vector3DFloat(x: 0, y: 1, z: 0)) {
        self.init(vector: Rotation3DFloat._lookRotation(target.vector - position.vector, up.vector))
    }

    public init(eye: Point3DFloat, target: Point3DFloat, up: Vector3DFloat = Vector3DFloat(x: 0, y: 1, z: 0)) {
        self.init(vector: Rotation3DFloat._lookRotation(target.vector - eye.vector, up.vector))
    }

    public init(quaternion: simd_quatf) {
        self.init(vector: quaternion.vector)
    }

    public static var identity: Rotation3DFloat { return Rotation3DFloat(vector: SIMD4<Float>(0, 0, 0, 1)) }
    public static var zero: Rotation3DFloat { return Rotation3DFloat(vector: SIMD4<Float>(0, 0, 0, 1)) }

    public var isIdentity: Bool {
        let q = vector
        return q.x == 0 && q.y == 0 && q.z == 0 && abs(q.w) == 1
    }

    public var isZero: Bool {
        return isIdentity
    }

    public var inverse: Rotation3DFloat {
        return Rotation3DFloat(vector: Rotation3DFloat._inverse(vector))
    }

    public var angle: Angle2DFloat {
        get {
            let q = Rotation3DFloat._normalize(vector)
            return Angle2DFloat(radians: 2 * Darwin.atan2(Vector3DFloat._length(SIMD3<Float>(q.x, q.y, q.z)), q.w))
        }
        set {
            self = Rotation3DFloat(angle: newValue, axis: axis)
        }
    }

    public var axis: RotationAxis3DFloat {
        get {
            let v = SIMD3<Float>(vector.x, vector.y, vector.z)
            let l = Vector3DFloat._length(v)
            return RotationAxis3DFloat(vector: l > 0 ? v / l : SIMD3<Float>(0, 0, 1))
        }
        set {
            self = Rotation3DFloat(angle: angle, axis: newValue)
        }
    }

    public func rotated(by rotation: Rotation3DFloat) -> Rotation3DFloat {
        return Rotation3DFloat(vector: Rotation3DFloat._mul(rotation.vector, vector))
    }

    public func rotated(by quaternion: simd_quatf) -> Rotation3DFloat {
        return Rotation3DFloat(vector: Rotation3DFloat._mul(quaternion.vector, vector))
    }


    public static func slerp(from: Rotation3DFloat, to: Rotation3DFloat, t: Float, along path: Rotation3D.SlerpPath = .shortest) -> Rotation3DFloat {
        let a = Rotation3DFloat._normalize(from.vector)
        var b = Rotation3DFloat._normalize(to.vector)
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
        if abs(d) > 1 - 1e-5 {
            return Rotation3DFloat(vector: Rotation3DFloat._normalize(a + (b - a) * t))
        }
        let th = Darwin.acos(Swift.min(Swift.max(d, -1), 1))
        let s = Darwin.sin(th)
        let wa = Darwin.sin((1 - t) * th) / s
        let wb = Darwin.sin(t * th) / s
        return Rotation3DFloat(vector: Rotation3DFloat._normalize(a * wa + b * wb))
    }

    // spline de quatérnios (squad) entre r1 e r2, com r0 e r3 como vizinhos
    public static func spline(leftEndpoint r0: Rotation3DFloat, from r1: Rotation3DFloat, to r2: Rotation3DFloat,
                              rightEndpoint r3: Rotation3DFloat, t: Float) -> Rotation3DFloat {
        func ctrl(_ prev: Rotation3DFloat, _ cur: Rotation3DFloat, _ next: Rotation3DFloat) -> Rotation3DFloat {
            let inv = cur.inverse
            let l1 = Rotation3DFloat._log(Rotation3DFloat._mul(inv.vector, next.vector))
            let l2 = Rotation3DFloat._log(Rotation3DFloat._mul(inv.vector, prev.vector))
            let e = Rotation3DFloat._exp(-(l1 + l2) / 4)
            return Rotation3DFloat(vector: Rotation3DFloat._mul(cur.vector, e))
        }
        let s1 = ctrl(r0, r1, r2)
        let s2 = ctrl(r1, r2, r3)
        let a = slerp(from: r1, to: r2, t: t)
        let b = slerp(from: s1, to: s2, t: t)
        return slerp(from: a, to: b, t: 2 * t * (1 - t), along: .automatic)
    }

    @usableFromInline
    internal static func _log(_ q: SIMD4<Float>) -> SIMD3<Float> {
        let v = SIMD3<Float>(q.x, q.y, q.z)
        let l = Vector3DFloat._length(v)
        if l < 1e-6 {
            return .zero
        }
        return v / l * Darwin.atan2(l, q.w)
    }

    @usableFromInline
    internal static func _exp(_ v: SIMD3<Float>) -> SIMD4<Float> {
        let th = Vector3DFloat._length(v)
        if th < 1e-6 {
            return SIMD4<Float>(0, 0, 0, 1)
        }
        let s = Darwin.sin(th) / th
        return SIMD4<Float>(v.x * s, v.y * s, v.z * s, Darwin.cos(th))
    }

    // decomposição balanço-torção: self = swing * twist, com twist em torno de twistAxis
    public func swingTwist(twistAxis: RotationAxis3DFloat) -> (swing: Rotation3DFloat, twist: Rotation3DFloat) {
        let t = twist(twistAxis: twistAxis)
        return (swing: Rotation3DFloat(vector: Rotation3DFloat._mul(vector, Rotation3DFloat._inverse(t.vector))), twist: t)
    }

    public func twist(twistAxis: RotationAxis3DFloat) -> Rotation3DFloat {
        let a = Vector3DFloat._normalize(twistAxis.vector)
        let v = SIMD3<Float>(vector.x, vector.y, vector.z)
        let p = a * Vector3DFloat._dot(v, a)
        let q = SIMD4<Float>(p.x, p.y, p.z, vector.w)
        if (q * q).sum() < 1e-12 {
            return Rotation3DFloat.identity
        }
        return Rotation3DFloat(vector: Rotation3DFloat._normalize(q))
    }

    public func swing(twistAxis: RotationAxis3DFloat) -> Rotation3DFloat {
        return swingTwist(twistAxis: twistAxis).swing
    }

    public func isApproximatelyEqual(to other: Rotation3DFloat, tolerance: Float = sqrt(.ulpOfOne)) -> Bool {
        let a = vector, b = other.vector
        let d1 = a - b, d2 = a + b
        let m1 = Swift.max(Swift.max(abs(d1.x), abs(d1.y)), Swift.max(abs(d1.z), abs(d1.w)))
        let m2 = Swift.max(Swift.max(abs(d2.x), abs(d2.y)), Swift.max(abs(d2.z), abs(d2.w)))
        return Swift.min(m1, m2) <= tolerance
    }
}

extension Rotation3DFloat: @unchecked Sendable {}


extension Rotation3DFloat: Equatable {
    public static func == (lhs: Rotation3DFloat, rhs: Rotation3DFloat) -> Bool {
        return lhs.vector == rhs.vector
    }
}

extension Rotation3DFloat: Hashable {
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

extension Rotation3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(vector.x)
        try c.encode(vector.y)
        try c.encode(vector.z)
        try c.encode(vector.w)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(Float.self)
        let b = try c.decode(Float.self)
        let d = try c.decode(Float.self)
        let w = try c.decode(Float.self)
        self.init(vector: SIMD4<Float>(a, b, d, w))
    }
}

extension Rotation3DFloat: CustomStringConvertible {
    public var description: String {
        return "(angle: \(angle), axis: \(axis))"
    }
}

extension Rotation3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["angle": angle, "axis": axis])
    }
}

extension Rotation3DFloat {
    // o produto por escalar escala o ângulo
    public static func * (lhs: Rotation3DFloat, rhs: Float) -> Rotation3DFloat {
        return Rotation3DFloat(angle: Angle2DFloat(radians: lhs.angle.radians * rhs), axis: lhs.axis)
    }

    public static func * (lhs: Float, rhs: Rotation3DFloat) -> Rotation3DFloat {
        return rhs * lhs
    }

    public static func * (lhs: Rotation3DFloat, rhs: Rotation3DFloat) -> Rotation3DFloat {
        return Rotation3DFloat(vector: Rotation3DFloat._mul(lhs.vector, rhs.vector))
    }

    public static func *= (lhs: inout Rotation3DFloat, rhs: Rotation3DFloat) {
        lhs = lhs * rhs
    }
}

// MARK: - Pose3DFloat

extension Pose3DFloat {
    public init(position: Point3DFloat = .zero, rotation: Rotation3DFloat) {
        self.init()
        self.position = position
        self.rotation = rotation
    }

    public init(position: simd_float3 = .zero, rotation: simd_quatf) {
        self.init()
        self.position = Point3DFloat(vector: position)
        self.rotation = Rotation3DFloat(quaternion: rotation)
    }

    public init(position: Point3DFloat = .zero, target: Point3DFloat, up: Vector3DFloat = Vector3DFloat(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = position
        self.rotation = Rotation3DFloat(position: position, target: target, up: up)
    }

    public init(forward: Vector3DFloat, up: Vector3DFloat = Vector3DFloat(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = Point3DFloat.zero
        self.rotation = Rotation3DFloat(forward: forward, up: up)
    }

    // só quando a matriz é rotação + translação (sem escala, cisalhamento ou projeção)
    public init?(_ matrix: simd_float4x4) {
        guard let s = ScaledPose3DFloat(matrix), abs(s.scale - 1) <= 1e-4 else { return nil }
        self.init()
        self.position = s.position
        self.rotation = s.rotation
    }

    public init?(matrix: simd_float4x4) {
        self.init(matrix)
    }

    public init?(transform: AffineTransform3DFloat) {
        self.init(AffineTransform3DFloat._to4x4(transform.matrix))
    }

    public init?(transform: ProjectiveTransform3DFloat) {
        self.init(transform.matrix)
    }

    public var matrix: simd_float4x4 {
        return ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(1, 1, 1), rotation: rotation.vector, translation: position.vector)
    }

    public var inverse: Pose3DFloat {
        let ri = rotation.inverse
        return Pose3DFloat(position: Point3DFloat(vector: -Rotation3DFloat._act(ri.vector, position.vector)), rotation: ri)
    }

    // self depois de transform: x -> self(transform(x))
    public func concatenating(_ transform: Pose3DFloat) -> Pose3DFloat {
        return Pose3DFloat(position: transform.position.applying(self), rotation: rotation * transform.rotation)
    }

    public func concatenating(_ transform: ScaledPose3DFloat) -> ScaledPose3DFloat {
        return ScaledPose3DFloat(position: self.position, rotation: self.rotation, scale: 1).concatenating(transform)
    }

    public static var identity: Pose3DFloat {
        return Pose3DFloat(position: Point3DFloat.zero, rotation: Rotation3DFloat.identity)
    }

    public var isIdentity: Bool {
        return position.isZero && rotation.isIdentity
    }

    // espelhar não é rotação: a pose guarda a posição espelhada e a rotação conjugada pelo espelho
    public func flipped(along axis: Axis3D) -> Pose3DFloat {
        let f = ProjectiveTransform3DFloat._flipMatrix(axis)
        let p = ProjectiveTransform3DFloat._point(f, position.vector)
        let (c0, c1, c2) = Rotation3DFloat._columns(rotation.vector)
        let s = SIMD3<Float>(f.columns.0.x, f.columns.1.y, f.columns.2.z)
        let m0 = s * c0 * s.x, m1 = s * c1 * s.y, m2 = s * c2 * s.z
        return Pose3DFloat(position: Point3DFloat(vector: p), rotation: Rotation3DFloat(vector: Rotation3DFloat._fromMatrix(m0, m1, m2)))
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    public func translated(by size: Size3DFloat) -> Pose3DFloat {
        return Pose3DFloat(position: position.translated(by: size), rotation: rotation)
    }

    public func translated(by offset: Vector3DFloat) -> Pose3DFloat {
        return Pose3DFloat(position: position.translated(by: offset), rotation: rotation)
    }

    public func rotated(by rotation: Rotation3DFloat) -> Pose3DFloat {
        return Pose3DFloat(position: position.rotated(by: rotation), rotation: rotation * self.rotation)
    }

    public func rotated(by quaternion: simd_quatf) -> Pose3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func isApproximatelyEqual(to other: Pose3DFloat, tolerance: Float = sqrt(.ulpOfOne)) -> Bool {
        return position.isApproximatelyEqual(to: other.position, tolerance: tolerance)
            && rotation.isApproximatelyEqual(to: other.rotation, tolerance: tolerance)
    }
}

extension Pose3DFloat: @unchecked Sendable {}

extension Pose3DFloat: Equatable {
    public static func == (lhs: Pose3DFloat, rhs: Pose3DFloat) -> Bool {
        return lhs.position == rhs.position && lhs.rotation == rhs.rotation
    }
}

extension Pose3DFloat: Hashable {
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

extension Pose3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(position)
        try c.encode(rotation)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let p = try c.decode(Point3DFloat.self)
        let r = try c.decode(Rotation3DFloat.self)
        self.init(position: p, rotation: r)
    }
}

extension Pose3DFloat: CustomStringConvertible {
    public var description: String {
        return "(position: \(position), rotation: \(rotation))"
    }
}

extension Pose3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["position": position, "rotation": rotation])
    }
}

extension Pose3DFloat {
    public static func * (lhs: Pose3DFloat, rhs: Pose3DFloat) -> Pose3DFloat { return lhs.concatenating(rhs) }
    public static func *= (lhs: inout Pose3DFloat, rhs: Pose3DFloat) { lhs = lhs * rhs }
}

// MARK: - ScaledPose3DFloat

extension ScaledPose3DFloat {
    public init(position: Point3DFloat = .zero, rotation: Rotation3DFloat, scale: Float = 1) {
        self.init()
        self.position = position
        self.rotation = rotation
        self.scale = scale
    }

    public init(position: simd_float3 = .zero, rotation: simd_quatf, scale: Float = 1) {
        self.init()
        self.position = Point3DFloat(vector: position)
        self.rotation = Rotation3DFloat(quaternion: rotation)
        self.scale = scale
    }

    public init(position: Point3DFloat = .zero, target: Point3DFloat, scale: Float = 1, up: Vector3DFloat = Vector3DFloat(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = position
        self.rotation = Rotation3DFloat(position: position, target: target, up: up)
        self.scale = scale
    }

    public init(forward: Vector3DFloat, scale: Float = 1, up: Vector3DFloat = Vector3DFloat(x: 0, y: 1, z: 0)) {
        self.init()
        self.position = Point3DFloat.zero
        self.rotation = Rotation3DFloat(forward: forward, up: up)
        self.scale = scale
    }

    // só quando a matriz é rotação, escala uniforme positiva e translação
    public init?(_ matrix: simd_float4x4) {
        let c = matrix.columns
        guard c.0.w == 0, c.1.w == 0, c.2.w == 0, c.3.w == 1 else { return nil }
        let a0 = SIMD3<Float>(c.0.x, c.0.y, c.0.z)
        let a1 = SIMD3<Float>(c.1.x, c.1.y, c.1.z)
        let a2 = SIMD3<Float>(c.2.x, c.2.y, c.2.z)
        let s = Vector3DFloat._length(a0)
        guard s > 0, abs(Vector3DFloat._length(a1) - s) <= 1e-4 * s, abs(Vector3DFloat._length(a2) - s) <= 1e-4 * s else { return nil }
        let r0 = a0 / s, r1 = a1 / s, r2 = a2 / s
        guard abs(Vector3DFloat._dot(r0, r1)) <= 1e-4, abs(Vector3DFloat._dot(r0, r2)) <= 1e-4, abs(Vector3DFloat._dot(r1, r2)) <= 1e-4,
              Vector3DFloat._dot(Vector3DFloat._cross(r0, r1), r2) > 0 else { return nil }
        self.init()
        self.position = Point3DFloat(vector: SIMD3<Float>(c.3.x, c.3.y, c.3.z))
        self.rotation = Rotation3DFloat(vector: Rotation3DFloat._fromMatrix(r0, r1, r2))
        self.scale = s
    }

    public init?(transform: AffineTransform3DFloat) {
        self.init(AffineTransform3DFloat._to4x4(transform.matrix))
    }

    public init?(transform: ProjectiveTransform3DFloat) {
        self.init(transform.matrix)
    }

    public var matrix: simd_float4x4 {
        return ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(repeating: scale), rotation: rotation.vector,
                                           translation: position.vector)
    }

    public var inverse: ScaledPose3DFloat {
        let ri = rotation.inverse
        let si = scale == 0 ? Float.infinity : 1 / scale
        return ScaledPose3DFloat(position: Point3DFloat(vector: -Rotation3DFloat._act(ri.vector, position.vector) * si), rotation: ri, scale: si)
    }

    public func concatenating(_ transform: ScaledPose3DFloat) -> ScaledPose3DFloat {
        return ScaledPose3DFloat(position: transform.position.applying(self), rotation: rotation * transform.rotation,
                            scale: scale * transform.scale)
    }

    public func concatenating(_ transform: Pose3DFloat) -> ScaledPose3DFloat {
        return ScaledPose3DFloat(position: transform.position.applying(self), rotation: rotation * transform.rotation, scale: scale)
    }

    public static var identity: ScaledPose3DFloat {
        return ScaledPose3DFloat(position: Point3DFloat.zero, rotation: Rotation3DFloat.identity, scale: 1)
    }

    public var isIdentity: Bool {
        return position.isZero && rotation.isIdentity && scale == 1
    }

    public func flipped(along axis: Axis3D) -> ScaledPose3DFloat {
        let p = Pose3DFloat(position: position, rotation: rotation).flipped(along: axis)
        return ScaledPose3DFloat(position: p.position, rotation: p.rotation, scale: scale)
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    public func translated(by size: Size3DFloat) -> ScaledPose3DFloat {
        return ScaledPose3DFloat(position: position.translated(by: size), rotation: rotation, scale: scale)
    }

    public func translated(by offset: Vector3DFloat) -> ScaledPose3DFloat {
        return ScaledPose3DFloat(position: position.translated(by: offset), rotation: rotation, scale: scale)
    }

    public func rotated(by rotation: Rotation3DFloat) -> ScaledPose3DFloat {
        return ScaledPose3DFloat(position: position.rotated(by: rotation), rotation: rotation * self.rotation, scale: scale)
    }

    public func rotated(by quaternion: simd_quatf) -> ScaledPose3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func isApproximatelyEqual(to other: ScaledPose3DFloat, tolerance: Float = sqrt(.ulpOfOne)) -> Bool {
        return position.isApproximatelyEqual(to: other.position, tolerance: tolerance)
            && rotation.isApproximatelyEqual(to: other.rotation, tolerance: tolerance)
            && abs(scale - other.scale) <= tolerance
    }
}

extension ScaledPose3DFloat: @unchecked Sendable {}

extension ScaledPose3DFloat: Equatable {
    public static func == (lhs: ScaledPose3DFloat, rhs: ScaledPose3DFloat) -> Bool {
        return lhs.position == rhs.position && lhs.rotation == rhs.rotation && lhs.scale == rhs.scale
    }
}

extension ScaledPose3DFloat: Hashable {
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

extension ScaledPose3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(position)
        try c.encode(rotation)
        try c.encode(scale)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let p = try c.decode(Point3DFloat.self)
        let r = try c.decode(Rotation3DFloat.self)
        let s = try c.decode(Float.self)
        self.init(position: p, rotation: r, scale: s)
    }
}

extension ScaledPose3DFloat: CustomStringConvertible {
    public var description: String {
        return "(position: \(position), rotation: \(rotation), scale: \(scale))"
    }
}

extension ScaledPose3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["position": position, "rotation": rotation, "scale": scale])
    }
}

extension ScaledPose3DFloat {
    public static func * (lhs: ScaledPose3DFloat, rhs: Pose3DFloat) -> ScaledPose3DFloat { return lhs.concatenating(rhs) }
    public static func * (lhs: ScaledPose3DFloat, rhs: ScaledPose3DFloat) -> ScaledPose3DFloat { return lhs.concatenating(rhs) }
    public static func * (lhs: Pose3DFloat, rhs: ScaledPose3DFloat) -> ScaledPose3DFloat { return lhs.concatenating(rhs) }
    public static func *= (lhs: inout ScaledPose3DFloat, rhs: ScaledPose3DFloat) { lhs = lhs * rhs }
}

// MARK: - AffineTransform3DFloat

extension AffineTransform3DFloat {
    public init() {
        self.init(matrix: AffineTransform3DFloat._to4x3(ProjectiveTransform3DFloat._identityMatrix))
    }

    public init(_ matrix: simd_float4x3) {
        self.init(matrix: matrix)
    }

    // descarta a última linha
    public init(truncating matrix: simd_float4x4) {
        self.init(matrix: AffineTransform3DFloat._to4x3(matrix))
    }

    public init?(_ matrix: simd_float4x4) {
        guard AffineTransform3DFloat._isAffine(matrix) else { return nil }
        self.init(matrix: AffineTransform3DFloat._to4x3(matrix))
    }

    public init?(matrix: simd_float4x4) {
        self.init(matrix)
    }

    public init?(projectiveTransform transform: ProjectiveTransform3DFloat) {
        self.init(transform.matrix)
    }

    public init(scale: Size3DFloat = Size3DFloat(width: 1.0, height: 1, depth: 1), rotation: Rotation3DFloat = .zero, translation: Size3DFloat) {
        self.init(matrix: AffineTransform3DFloat._to4x3(ProjectiveTransform3DFloat._from(scale: scale.vector, rotation: rotation.vector,
                                                                              translation: translation.vector)))
    }

    public init(scale: Size3DFloat = Size3DFloat(width: 1.0, height: 1, depth: 1), rotation: Rotation3DFloat = .zero, translation: Vector3DFloat = .zero) {
        self.init(matrix: AffineTransform3DFloat._to4x3(ProjectiveTransform3DFloat._from(scale: scale.vector, rotation: rotation.vector,
                                                                              translation: translation.vector)))
    }

    public init(scale: Size3DFloat) {
        self.init(scale: scale, rotation: Rotation3DFloat.identity, translation: Vector3DFloat.zero)
    }

    public init(rotation: Rotation3DFloat) {
        self.init(scale: Size3DFloat.one, rotation: rotation, translation: Vector3DFloat.zero)
    }

    public init(translation: Vector3DFloat) {
        self.init(scale: Size3DFloat.one, rotation: Rotation3DFloat.identity, translation: translation)
    }

    public init(translation: Size3DFloat) {
        self.init(scale: Size3DFloat.one, rotation: Rotation3DFloat.identity, translation: Vector3DFloat(vector: translation.vector))
    }

    public init(shear: AxisWithFactorsFloat) {
        self.init(matrix: AffineTransform3DFloat._to4x3(ProjectiveTransform3DFloat._shearMatrix(shear)))
    }

    public init(pose: Pose3DFloat) {
        self.init(matrix: AffineTransform3DFloat._to4x3(pose.matrix))
    }

    public init(scaledPose: ScaledPose3DFloat) {
        self.init(matrix: AffineTransform3DFloat._to4x3(scaledPose.matrix))
    }

    public static var identity: AffineTransform3DFloat {
        return AffineTransform3DFloat()
    }

    public var matrix4x4: simd_float4x4 {
        return _m4
    }

    public var matrix3x3: simd_float3x3 {
        let c = matrix.columns
        return simd_float3x3(columns: (c.0, c.1, c.2))
    }

    public var translation: Vector3DFloat {
        get { return Vector3DFloat(vector: matrix.columns.3) }
        set { matrix.columns.3 = newValue.vector }
    }

    public var offset: Vector3DFloat {
        get { return translation }
        set { translation = newValue }
    }

    public var columns: (Vector3DFloat, Vector3DFloat, Vector3DFloat, Vector3DFloat) {
        let c = matrix.columns
        return (Vector3DFloat(vector: c.0), Vector3DFloat(vector: c.1), Vector3DFloat(vector: c.2), Vector3DFloat(vector: c.3))
    }

    public var isIdentity: Bool {
        return _m4 == ProjectiveTransform3DFloat._identityMatrix
    }

    public var isTranslation: Bool {
        let c = matrix.columns
        return c.0 == SIMD3<Float>(1, 0, 0) && c.1 == SIMD3<Float>(0, 1, 0) && c.2 == SIMD3<Float>(0, 0, 1)
    }

    public var isInvertible: Bool {
        return ProjectiveTransform3DFloat._inverse(_m4) != nil
    }

    // eixos ortogonais entre si (sem cisalhamento)
    public var isRectilinear: Bool {
        let c = matrix.columns
        let t: Float = 1e-5
        return abs(Vector3DFloat._dot(c.0, c.1)) <= t && abs(Vector3DFloat._dot(c.0, c.2)) <= t && abs(Vector3DFloat._dot(c.1, c.2)) <= t
    }

    public var isUniform: Bool {
        return isUniform(overDimensions: .all)
    }

    public func isUniform(overDimensions: Dimension3DSet) -> Bool {
        guard isRectilinear else { return false }
        let c = matrix.columns
        var ls = [Float]()
        if overDimensions.contains(.x) { ls.append(Vector3DFloat._length(c.0)) }
        if overDimensions.contains(.y) { ls.append(Vector3DFloat._length(c.1)) }
        if overDimensions.contains(.z) { ls.append(Vector3DFloat._length(c.2)) }
        guard let f = ls.first else { return true }
        return ls.allSatisfy { abs($0 - f) <= 1e-5 * Swift.max(1, abs(f)) }
    }

    public var scale: Size3DFloat {
        let c = matrix.columns
        return Size3DFloat(width: Vector3DFloat._length(c.0), height: Vector3DFloat._length(c.1), depth: Vector3DFloat._length(c.2))
    }

    public var rotation: Rotation3DFloat? {
        guard isRectilinear else { return nil }
        let s = scale
        guard s.width > 0, s.height > 0, s.depth > 0 else { return nil }
        let c = matrix.columns
        let r0 = c.0 / s.width, r1 = c.1 / s.height, r2 = c.2 / s.depth
        guard Vector3DFloat._dot(Vector3DFloat._cross(r0, r1), r2) > 0 else { return nil }
        return Rotation3DFloat(vector: Rotation3DFloat._fromMatrix(r0, r1, r2))
    }

    public var inverse: AffineTransform3DFloat? {
        guard let inv = ProjectiveTransform3DFloat._inverse(_m4) else { return nil }
        return AffineTransform3DFloat(matrix: AffineTransform3DFloat._to4x3(inv))
    }

    public func inverted() -> AffineTransform3DFloat? {
        return inverse
    }

    // self depois de transform
    public func concatenating(_ transform: AffineTransform3DFloat) -> AffineTransform3DFloat {
        return AffineTransform3DFloat(matrix: AffineTransform3DFloat._to4x3(ProjectiveTransform3DFloat._mulMM(_m4, transform._m4)))
    }

    public func isApproximatelyEqual(to other: AffineTransform3DFloat, tolerance: Float = sqrt(.ulpOfOne)) -> Bool {
        return ProjectiveTransform3DFloat._approx(_m4, other._m4, tolerance)
    }

    internal func _then(_ m: simd_float4x4) -> AffineTransform3DFloat {
        return AffineTransform3DFloat(matrix: AffineTransform3DFloat._to4x3(ProjectiveTransform3DFloat._mulMM(m, _m4)))
    }

    public func sheared(_ shear: AxisWithFactorsFloat) -> AffineTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._shearMatrix(shear))
    }

    public func scaledBy(x: Float = 1, y: Float = 1, z: Float = 1) -> AffineTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(x, y, z), rotation: SIMD4<Float>(0, 0, 0, 1), translation: .zero))
    }

    public func scaled(by size: Size3DFloat) -> AffineTransform3DFloat {
        return scaledBy(x: size.width, y: size.height, z: size.depth)
    }

    public func uniformlyScaled(by scale: Float) -> AffineTransform3DFloat {
        return scaledBy(x: scale, y: scale, z: scale)
    }

    public func rotated(by rotation: Rotation3DFloat) -> AffineTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(1, 1, 1), rotation: rotation.vector, translation: .zero))
    }

    public func rotated(by quaternion: simd_quatf) -> AffineTransform3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func translated(by size: Size3DFloat) -> AffineTransform3DFloat {
        var r = self
        r.matrix.columns.3 += size.vector
        return r
    }

    public func translated(by vector: Vector3DFloat) -> AffineTransform3DFloat {
        var r = self
        r.matrix.columns.3 += vector.vector
        return r
    }

    public func flipped(along axis: Axis3D) -> AffineTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._flipMatrix(axis))
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    // a mesma transformação escrita na base de `to` em vez da de `from`
    public func changeBasis(from: AffineTransform3DFloat = .identity, to: AffineTransform3DFloat) -> AffineTransform3DFloat? {
        guard let toInv = to.inverse, let fromInv = from.inverse else { return nil }
        let m = ProjectiveTransform3DFloat._mulMM(ProjectiveTransform3DFloat._mulMM(toInv._m4, from._m4),
                                             ProjectiveTransform3DFloat._mulMM(_m4, ProjectiveTransform3DFloat._mulMM(fromInv._m4, to._m4)))
        return AffineTransform3DFloat(matrix: AffineTransform3DFloat._to4x3(m))
    }
}

extension AffineTransform3DFloat: @unchecked Sendable {}

extension AffineTransform3DFloat: Equatable {
    public static func == (lhs: AffineTransform3DFloat, rhs: AffineTransform3DFloat) -> Bool {
        return lhs._m4 == rhs._m4
    }
}

extension AffineTransform3DFloat: Hashable {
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

extension AffineTransform3DFloat: Codable {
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
        var cols = [SIMD3<Float>]()
        for _ in 0..<4 {
            let a = try c.decode(Float.self)
            let b = try c.decode(Float.self)
            let d = try c.decode(Float.self)
            cols.append(SIMD3<Float>(a, b, d))
        }
        self.init(matrix: simd_float4x3(columns: (cols[0], cols[1], cols[2], cols[3])))
    }
}

extension AffineTransform3DFloat: CustomStringConvertible {
    public var description: String {
        let c = matrix.columns
        return "(\(c.0), \(c.1), \(c.2), \(c.3))"
    }
}

extension AffineTransform3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["matrix": matrix])
    }
}

extension AffineTransform3DFloat {
    public static func * (lhs: AffineTransform3DFloat, rhs: AffineTransform3DFloat) -> AffineTransform3DFloat { return lhs.concatenating(rhs) }
    public static func *= (lhs: inout AffineTransform3DFloat, rhs: AffineTransform3DFloat) { lhs = lhs * rhs }
}

// MARK: - ProjectiveTransform3DFloat

extension ProjectiveTransform3DFloat {
    public init() {
        self.init(matrix: ProjectiveTransform3DFloat._identityMatrix)
    }

    public init(_ matrix: simd_float4x4) {
        self.init(matrix: matrix)
    }

    public init(_ transform: AffineTransform3DFloat) {
        self.init(matrix: transform._m4)
    }

    public init(scale: Size3DFloat = Size3DFloat(width: 1.0, height: 1, depth: 1), rotation: Rotation3DFloat = .zero, translation: Size3DFloat) {
        self.init(matrix: ProjectiveTransform3DFloat._from(scale: scale.vector, rotation: rotation.vector, translation: translation.vector))
    }

    public init(scale: Size3DFloat = Size3DFloat(width: 1.0, height: 1, depth: 1), rotation: Rotation3DFloat = .zero, translation: Vector3DFloat = .zero) {
        self.init(matrix: ProjectiveTransform3DFloat._from(scale: scale.vector, rotation: rotation.vector, translation: translation.vector))
    }

    public init(scale: Size3DFloat) {
        self.init(scale: scale, rotation: Rotation3DFloat.identity, translation: Vector3DFloat.zero)
    }

    public init(rotation: Rotation3DFloat) {
        self.init(scale: Size3DFloat.one, rotation: rotation, translation: Vector3DFloat.zero)
    }

    public init(translation: Vector3DFloat) {
        self.init(scale: Size3DFloat.one, rotation: Rotation3DFloat.identity, translation: translation)
    }

    public init(translation: Size3DFloat) {
        self.init(scale: Size3DFloat.one, rotation: Rotation3DFloat.identity, translation: Vector3DFloat(vector: translation.vector))
    }

    public init(pose: Pose3DFloat) {
        self.init(matrix: pose.matrix)
    }

    public init(scaledPose: ScaledPose3DFloat) {
        self.init(matrix: scaledPose.matrix)
    }

    public init(shear: AxisWithFactorsFloat) {
        self.init(matrix: ProjectiveTransform3DFloat._shearMatrix(shear))
    }

    // perspectiva destra olhando para -z, profundidade em [0, 1] (reverseZ: 1 no plano próximo)
    public init(fovyRadians: Float, aspectRatio: Float, nearZ: Float, farZ: Float, reverseZ: Bool) {
        let ys = 1 / Darwin.tan(fovyRadians / 2)
        let xs = ys / aspectRatio
        let zs: Float
        let zt: Float
        if reverseZ {
            zs = nearZ / (farZ - nearZ)
            zt = farZ * zs
        } else {
            zs = farZ / (nearZ - farZ)
            zt = nearZ * zs
        }
        self.init(matrix: simd_float4x4(columns: (SIMD4<Float>(xs, 0, 0, 0), SIMD4<Float>(0, ys, 0, 0),
                                                   SIMD4<Float>(0, 0, zs, -1), SIMD4<Float>(0, 0, zt, 0))))
    }

    public init(fovyRadians: Float, aspectRatio: Float, nearZ: Float, farZ: Float) {
        self.init(fovyRadians: fovyRadians, aspectRatio: aspectRatio, nearZ: nearZ, farZ: farZ, reverseZ: false)
    }

    public init(fovY: Angle2DFloat, aspectRatio: Float, nearZ: Float, farZ: Float, reverseZ: Bool) {
        self.init(fovyRadians: fovY.radians, aspectRatio: aspectRatio, nearZ: nearZ, farZ: farZ, reverseZ: reverseZ)
    }

    public init(fovY: Angle2DFloat, aspectRatio: Float, nearZ: Float, farZ: Float) {
        self.init(fovyRadians: fovY.radians, aspectRatio: aspectRatio, nearZ: nearZ, farZ: farZ, reverseZ: false)
    }

    // frustum pelas tangentes dos meios-ângulos de cada lado
    public init(leftTangent: Float, rightTangent: Float, topTangent: Float, bottomTangent: Float,
                nearZ: Float, farZ: Float, reverseZ: Bool) {
        let w = rightTangent + leftTangent
        let h = topTangent + bottomTangent
        let xs = 2 / w
        let ys = 2 / h
        let xo = (rightTangent - leftTangent) / w
        let yo = (topTangent - bottomTangent) / h
        let zs: Float
        let zt: Float
        if reverseZ {
            zs = nearZ / (farZ - nearZ)
            zt = farZ * zs
        } else {
            zs = farZ / (nearZ - farZ)
            zt = nearZ * zs
        }
        self.init(matrix: simd_float4x4(columns: (SIMD4<Float>(xs, 0, 0, 0), SIMD4<Float>(0, ys, 0, 0),
                                                   SIMD4<Float>(xo, yo, zs, -1), SIMD4<Float>(0, 0, zt, 0))))
    }

    public static var identity: ProjectiveTransform3DFloat {
        return ProjectiveTransform3DFloat()
    }

    public var translation: Vector3DFloat {
        get {
            let c = matrix.columns.3
            return Vector3DFloat(x: c.x, y: c.y, z: c.z)
        }
        set {
            matrix.columns.3.x = newValue.x
            matrix.columns.3.y = newValue.y
            matrix.columns.3.z = newValue.z
        }
    }

    public var offset: Vector3DFloat {
        get { return translation }
        set { translation = newValue }
    }

    public var isAffine: Bool {
        return AffineTransform3DFloat._isAffine(matrix)
    }

    public var is3DProjection: Bool {
        return !isAffine
    }

    public var isIdentity: Bool {
        return matrix == ProjectiveTransform3DFloat._identityMatrix
    }

    public var isTranslation: Bool {
        let c = matrix.columns
        return c.0 == SIMD4<Float>(1, 0, 0, 0) && c.1 == SIMD4<Float>(0, 1, 0, 0) && c.2 == SIMD4<Float>(0, 0, 1, 0)
            && c.3.w == 1
    }

    public var isInvertible: Bool {
        return ProjectiveTransform3DFloat._inverse(matrix) != nil
    }

    public var isRectilinear: Bool {
        return isAffine && AffineTransform3DFloat(truncating: matrix).isRectilinear
    }

    public var isUniform: Bool {
        return isUniform(overDimensions: .all)
    }

    public func isUniform(overDimensions: Dimension3DSet) -> Bool {
        return isAffine && AffineTransform3DFloat(truncating: matrix).isUniform(overDimensions: overDimensions)
    }

    public var rotation: Rotation3DFloat? {
        guard isAffine else { return nil }
        return AffineTransform3DFloat(truncating: matrix).rotation
    }

    public var scale: Size3DFloat? {
        guard isAffine, isRectilinear else { return nil }
        return AffineTransform3DFloat(truncating: matrix).scale
    }

    public var scaleComponent: Size3DFloat {
        return AffineTransform3DFloat(truncating: matrix).scale
    }

    public var inverse: ProjectiveTransform3DFloat? {
        guard let inv = ProjectiveTransform3DFloat._inverse(matrix) else { return nil }
        return ProjectiveTransform3DFloat(matrix: inv)
    }

    public func inverted() -> ProjectiveTransform3DFloat? {
        return inverse
    }

    public func concatenating(_ transform: ProjectiveTransform3DFloat) -> ProjectiveTransform3DFloat {
        return ProjectiveTransform3DFloat(matrix: ProjectiveTransform3DFloat._mulMM(matrix, transform.matrix))
    }

    public func isApproximatelyEqual(to other: ProjectiveTransform3DFloat, tolerance: Float = sqrt(.ulpOfOne)) -> Bool {
        return ProjectiveTransform3DFloat._approx(matrix, other.matrix, tolerance)
    }

    internal func _then(_ m: simd_float4x4) -> ProjectiveTransform3DFloat {
        return ProjectiveTransform3DFloat(matrix: ProjectiveTransform3DFloat._mulMM(m, matrix))
    }

    public func flipped(along axis: Axis3D) -> ProjectiveTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._flipMatrix(axis))
    }

    public mutating func flip(along axis: Axis3D) {
        self = flipped(along: axis)
    }

    public func scaledBy(x: Float, y: Float, z: Float) -> ProjectiveTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(x, y, z), rotation: SIMD4<Float>(0, 0, 0, 1), translation: .zero))
    }

    public func scaled(by size: Size3DFloat) -> ProjectiveTransform3DFloat {
        return scaledBy(x: size.width, y: size.height, z: size.depth)
    }

    public func uniformlyScaled(by scale: Float) -> ProjectiveTransform3DFloat {
        return scaledBy(x: scale, y: scale, z: scale)
    }

    public func sheared(_ shear: AxisWithFactorsFloat) -> ProjectiveTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._shearMatrix(shear))
    }

    public func rotated(by rotation: Rotation3DFloat) -> ProjectiveTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(1, 1, 1), rotation: rotation.vector, translation: .zero))
    }

    public func rotated(by quaternion: simd_quatf) -> ProjectiveTransform3DFloat {
        return rotated(by: Rotation3DFloat(quaternion: quaternion))
    }

    public func translated(by size: Size3DFloat) -> ProjectiveTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(1, 1, 1), rotation: SIMD4<Float>(0, 0, 0, 1),
                                                 translation: size.vector))
    }

    public func translated(by vector: Vector3DFloat) -> ProjectiveTransform3DFloat {
        return _then(ProjectiveTransform3DFloat._from(scale: SIMD3<Float>(1, 1, 1), rotation: SIMD4<Float>(0, 0, 0, 1),
                                                 translation: vector.vector))
    }
}

extension ProjectiveTransform3DFloat: @unchecked Sendable {}

extension ProjectiveTransform3DFloat: Equatable {
    public static func == (lhs: ProjectiveTransform3DFloat, rhs: ProjectiveTransform3DFloat) -> Bool {
        return lhs.matrix == rhs.matrix
    }
}

extension ProjectiveTransform3DFloat: Hashable {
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

extension ProjectiveTransform3DFloat: Codable {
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
        var cols = [SIMD4<Float>]()
        for _ in 0..<4 {
            let a = try c.decode(Float.self)
            let b = try c.decode(Float.self)
            let d = try c.decode(Float.self)
            let w = try c.decode(Float.self)
            cols.append(SIMD4<Float>(a, b, d, w))
        }
        self.init(matrix: simd_float4x4(columns: (cols[0], cols[1], cols[2], cols[3])))
    }
}

extension ProjectiveTransform3DFloat: CustomStringConvertible {
    public var description: String {
        let c = matrix.columns
        return "(\(c.0), \(c.1), \(c.2), \(c.3))"
    }
}

extension ProjectiveTransform3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["matrix": matrix])
    }
}

extension ProjectiveTransform3DFloat {
    public static func * (lhs: ProjectiveTransform3DFloat, rhs: ProjectiveTransform3DFloat) -> ProjectiveTransform3DFloat {
        return lhs.concatenating(rhs)
    }

    public static func *= (lhs: inout ProjectiveTransform3DFloat, rhs: ProjectiveTransform3DFloat) {
        lhs = lhs * rhs
    }
}

// MARK: - SphericalCoordinates3DFloat (inclinação a partir de +y, azimute em torno de y a partir de +z para +x)

extension SphericalCoordinates3DFloat {
    public init(radius: Float, inclination: Angle2DFloat, azimuth: Angle2DFloat) {
        self.init(vector: SIMD3<Float>(radius, inclination.radians, azimuth.radians))
    }

    public init(x: Float, y: Float, z: Float) {
        let r = (x * x + y * y + z * z).squareRoot()
        let inc = r == 0 ? 0 : Darwin.acos(Swift.min(Swift.max(y / r, -1), 1))
        self.init(vector: SIMD3<Float>(r, inc, Darwin.atan2(x, z)))
    }

    public init(_ vector: simd_float3) {
        self.init(x: vector.x, y: vector.y, z: vector.z)
    }

    public init(_ point: Point3DFloat) {
        self.init(x: point.x, y: point.y, z: point.z)
    }

    public init(_ vector: Vector3DFloat) {
        self.init(x: vector.x, y: vector.y, z: vector.z)
    }

    @usableFromInline
    internal var _cartesian: SIMD3<Float> {
        let r = radius, i = inclination.radians, a = azimuth.radians
        return SIMD3<Float>(r * Darwin.sin(i) * Darwin.sin(a), r * Darwin.cos(i), r * Darwin.sin(i) * Darwin.cos(a))
    }
}

extension Point3DFloat {
    public init(_ coords: SphericalCoordinates3DFloat) {
        self.init(vector: coords._cartesian)
    }
}

extension Vector3DFloat {
    public init(_ coords: SphericalCoordinates3DFloat) {
        self.init(vector: coords._cartesian)
    }
}

extension SphericalCoordinates3DFloat: @unchecked Sendable {}

extension SphericalCoordinates3DFloat: Equatable {
    public static func == (lhs: SphericalCoordinates3DFloat, rhs: SphericalCoordinates3DFloat) -> Bool {
        return lhs.radius == rhs.radius && lhs.inclination == rhs.inclination && lhs.azimuth == rhs.azimuth
    }
}

extension SphericalCoordinates3DFloat: Hashable {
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

extension SphericalCoordinates3DFloat: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(radius)
        try c.encode(inclination)
        try c.encode(azimuth)
    }

    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let r = try c.decode(Float.self)
        let i = try c.decode(Angle2DFloat.self)
        let a = try c.decode(Angle2DFloat.self)
        self.init(radius: r, inclination: i, azimuth: a)
    }
}

extension SphericalCoordinates3DFloat: CustomStringConvertible {
    public var description: String {
        return "(radius: \(radius), inclination: \(inclination), azimuth: \(azimuth))"
    }
}

extension SphericalCoordinates3DFloat: CustomReflectable {
    public var customMirror: Mirror {
        return Mirror(self, children: ["radius": radius, "inclination": inclination, "azimuth": azimuth])
    }
}

// MARK: - simd

extension SIMD4 where Scalar == Float {
    public init(_ point: Point3DFloat) { self.init(point.x, point.y, point.z, 1) }
    public init(_ vector: Vector3DFloat) { self.init(vector.x, vector.y, vector.z, 0) }
    public init(_ size: Size3DFloat) { self.init(size.width, size.height, size.depth, 0) }
    public init(_ point: SphericalCoordinates3DFloat) { self.init(point.radius, point.inclination.radians, point.azimuth.radians, 0) }
    public init(_ point: Rotation3DFloat) { self.init(point.vector.x, point.vector.y, point.vector.z, point.vector.w) }
    public init(_ point: RotationAxis3DFloat) { self.init(point.vector.x, point.vector.y, point.vector.z, 0) }
}

extension Point3DFloat {
    public init(_ source: simd_packed_float4) { self.init(vector: SIMD3<Float>(source.x, source.y, source.z)) }
}

extension Vector3DFloat {
    public init(_ source: simd_packed_float4) { self.init(vector: SIMD3<Float>(source.x, source.y, source.z)) }
}

extension Size3DFloat {
    public init(_ source: simd_packed_float4) { self.init(vector: SIMD3<Float>(source.x, source.y, source.z)) }
}

extension SphericalCoordinates3DFloat {
    public init(_ source: simd_packed_float4) { self.init(vector: SIMD3<Float>(source.x, source.y, source.z)) }
}

extension Rotation3DFloat {
    public init(_ source: simd_packed_float4) { self.init(vector: SIMD4<Float>(source.x, source.y, source.z, source.w)) }
}

extension RotationAxis3DFloat {
    public init(_ source: simd_packed_float4) { self.init(vector: SIMD3<Float>(source.x, source.y, source.z)) }
}
