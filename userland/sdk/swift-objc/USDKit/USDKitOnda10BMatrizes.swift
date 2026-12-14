// USDKit (onda 10, parte B): USDValue.Matrix2/3/4 (d e f) e USDValue.Quatf/d/h.
// As matrizes guardam por linhas, como o GfMatrix (vetor linha, translação na última linha); as conversões para o
// simd e o Spatial (por colunas) copiam a mesma memória. Matrix*f não é tipo de atributo do USD (só valor).
// Gerado a partir das assinaturas do USDKit.swiftinterface.

import Foundation
import Spatial
import simd

extension USDValue {
    @frozen public struct Matrix4d: Sendable {
        public typealias VectorType = InlineArray<4, Double>
        internal var _storage: InlineArray<16, Double>

        public init(_ m00: Double, _ m01: Double, _ m02: Double, _ m03: Double, _ m10: Double, _ m11: Double, _ m12: Double, _ m13: Double, _ m20: Double, _ m21: Double, _ m22: Double, _ m23: Double, _ m30: Double, _ m31: Double, _ m32: Double, _ m33: Double) {
            _storage = [m00, m01, m02, m03, m10, m11, m12, m13, m20, m21, m22, m23, m30, m31, m32, m33]
        }
        public init(diagonal s: Double) {
            _storage = InlineArray(repeating: 0)
            for i in 0..<4 { _storage[i * 4 + i] = s }
        }
        /// O Gf guarda por linhas (vetor linha); o simd por colunas (vetor coluna): a linha i do Gf é a coluna i do
        /// simd, a mesma memória.
        public init(_ projectiveTransform: ProjectiveTransform3D) {
            let m = projectiveTransform.matrix
            _storage = InlineArray(repeating: 0)
            for r in 0..<4 { for c in 0..<4 { _storage[r * 4 + c] = Double(m[r][c]) } }
        }
        /// O Gf guarda por linhas (vetor linha); o simd por colunas (vetor coluna): a linha i do Gf é a coluna i do
        /// simd, a mesma memória.
        public init(_ projectiveTransform: ProjectiveTransform3DFloat) {
            let m = projectiveTransform.matrix
            _storage = InlineArray(repeating: 0)
            for r in 0..<4 { for c in 0..<4 { _storage[r * 4 + c] = Double(m[r][c]) } }
        }
        public var projectiveTransform: ProjectiveTransform3D {
            var m = simd_double4x4()
            for r in 0..<4 { for c in 0..<4 { m[r][c] = _storage[r * 4 + c] } }
            return ProjectiveTransform3D(matrix: m)
        }
        /// A linha \(index) (o GfMatrix indexa por linha).
        public subscript(index: Int) -> USDValue.Matrix4d.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for c in 0..<4 { v[c] = _storage[index * 4 + c] }
                return v
            }
            set { for c in 0..<4 { _storage[index * 4 + c] = newValue[c] } }
        }
        public subscript(column index: Int) -> USDValue.Matrix4d.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for r in 0..<4 { v[r] = _storage[r * 4 + index] }
                return v
            }
            set { for r in 0..<4 { _storage[r * 4 + index] = newValue[r] } }
        }
    }
}

extension USDValue.Matrix4d: Equatable {
    public static func == (lhs: USDValue.Matrix4d, rhs: USDValue.Matrix4d) -> Bool {
        for i in 0..<16 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Matrix4d: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<16 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Matrix4d: BitwiseCopyable {}

extension USDValue.Matrix4d: CustomStringConvertible {
    /// Como o operator<< do GfMatrix: "( (1, 0), (0, 1) )".
    public var description: String {
        var linhas: [String] = []
        for r in 0..<4 {
            var l: [String] = []
            for c in 0..<4 { l.append(_MOSV.numero(_storage[r * 4 + c])) }
            linhas.append(_MOSV.tupla(l))
        }
        return "( " + linhas.joined(separator: ", ") + " )"
    }
}

extension USDValue {
    @frozen public struct Matrix4f: Sendable {
        public typealias VectorType = InlineArray<4, Float>
        internal var _storage: InlineArray<16, Float>

        public init(_ m00: Float, _ m01: Float, _ m02: Float, _ m03: Float, _ m10: Float, _ m11: Float, _ m12: Float, _ m13: Float, _ m20: Float, _ m21: Float, _ m22: Float, _ m23: Float, _ m30: Float, _ m31: Float, _ m32: Float, _ m33: Float) {
            _storage = [m00, m01, m02, m03, m10, m11, m12, m13, m20, m21, m22, m23, m30, m31, m32, m33]
        }
        public init(diagonal s: Float) {
            _storage = InlineArray(repeating: 0)
            for i in 0..<4 { _storage[i * 4 + i] = s }
        }
        /// O Gf guarda por linhas (vetor linha); o simd por colunas (vetor coluna): a linha i do Gf é a coluna i do
        /// simd, a mesma memória.
        public init(_ projectiveTransform: ProjectiveTransform3DFloat) {
            let m = projectiveTransform.matrix
            _storage = InlineArray(repeating: 0)
            for r in 0..<4 { for c in 0..<4 { _storage[r * 4 + c] = Float(m[r][c]) } }
        }
        public var projectiveTransform: ProjectiveTransform3DFloat {
            var m = simd_float4x4()
            for r in 0..<4 { for c in 0..<4 { m[r][c] = _storage[r * 4 + c] } }
            return ProjectiveTransform3DFloat(matrix: m)
        }
        /// A linha \(index) (o GfMatrix indexa por linha).
        public subscript(index: Int) -> USDValue.Matrix4f.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for c in 0..<4 { v[c] = _storage[index * 4 + c] }
                return v
            }
            set { for c in 0..<4 { _storage[index * 4 + c] = newValue[c] } }
        }
        public subscript(column index: Int) -> USDValue.Matrix4f.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for r in 0..<4 { v[r] = _storage[r * 4 + index] }
                return v
            }
            set { for r in 0..<4 { _storage[r * 4 + index] = newValue[r] } }
        }
    }
}

extension USDValue.Matrix4f: Equatable {
    public static func == (lhs: USDValue.Matrix4f, rhs: USDValue.Matrix4f) -> Bool {
        for i in 0..<16 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Matrix4f: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<16 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Matrix4f: BitwiseCopyable {}

extension USDValue.Matrix4f: CustomStringConvertible {
    /// Como o operator<< do GfMatrix: "( (1, 0), (0, 1) )".
    public var description: String {
        var linhas: [String] = []
        for r in 0..<4 {
            var l: [String] = []
            for c in 0..<4 { l.append(_MOSV.numero(_storage[r * 4 + c])) }
            linhas.append(_MOSV.tupla(l))
        }
        return "( " + linhas.joined(separator: ", ") + " )"
    }
}

extension USDValue {
    @frozen public struct Matrix3d: Sendable {
        public typealias VectorType = InlineArray<3, Double>
        internal var _storage: InlineArray<9, Double>

        public init(_ m00: Double, _ m01: Double, _ m02: Double, _ m10: Double, _ m11: Double, _ m12: Double, _ m20: Double, _ m21: Double, _ m22: Double) {
            _storage = [m00, m01, m02, m10, m11, m12, m20, m21, m22]
        }
        public init(diagonal s: Double) {
            _storage = InlineArray(repeating: 0)
            for i in 0..<3 { _storage[i * 3 + i] = s }
        }
        public init(_ matrix: simd_double3x3) {
            _storage = InlineArray(repeating: 0)
            for r in 0..<3 { for c in 0..<3 { _storage[r * 3 + c] = matrix[r][c] } }
        }
        public var matrix: simd_double3x3 {
            var m = simd_double3x3()
            for r in 0..<3 { for c in 0..<3 { m[r][c] = _storage[r * 3 + c] } }
            return m
        }
        /// A linha \(index) (o GfMatrix indexa por linha).
        public subscript(index: Int) -> USDValue.Matrix3d.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for c in 0..<3 { v[c] = _storage[index * 3 + c] }
                return v
            }
            set { for c in 0..<3 { _storage[index * 3 + c] = newValue[c] } }
        }
        public subscript(column index: Int) -> USDValue.Matrix3d.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for r in 0..<3 { v[r] = _storage[r * 3 + index] }
                return v
            }
            set { for r in 0..<3 { _storage[r * 3 + index] = newValue[r] } }
        }
    }
}

extension USDValue.Matrix3d: Equatable {
    public static func == (lhs: USDValue.Matrix3d, rhs: USDValue.Matrix3d) -> Bool {
        for i in 0..<9 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Matrix3d: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<9 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Matrix3d: BitwiseCopyable {}

extension USDValue.Matrix3d: CustomStringConvertible {
    /// Como o operator<< do GfMatrix: "( (1, 0), (0, 1) )".
    public var description: String {
        var linhas: [String] = []
        for r in 0..<3 {
            var l: [String] = []
            for c in 0..<3 { l.append(_MOSV.numero(_storage[r * 3 + c])) }
            linhas.append(_MOSV.tupla(l))
        }
        return "( " + linhas.joined(separator: ", ") + " )"
    }
}

extension USDValue {
    @frozen public struct Matrix3f: Sendable {
        public typealias VectorType = InlineArray<3, Float>
        internal var _storage: InlineArray<9, Float>

        public init(_ m00: Float, _ m01: Float, _ m02: Float, _ m10: Float, _ m11: Float, _ m12: Float, _ m20: Float, _ m21: Float, _ m22: Float) {
            _storage = [m00, m01, m02, m10, m11, m12, m20, m21, m22]
        }
        public init(diagonal s: Float) {
            _storage = InlineArray(repeating: 0)
            for i in 0..<3 { _storage[i * 3 + i] = s }
        }
        public init(_ matrix: simd_float3x3) {
            _storage = InlineArray(repeating: 0)
            for r in 0..<3 { for c in 0..<3 { _storage[r * 3 + c] = matrix[r][c] } }
        }
        public var matrix: simd_float3x3 {
            var m = simd_float3x3()
            for r in 0..<3 { for c in 0..<3 { m[r][c] = _storage[r * 3 + c] } }
            return m
        }
        /// A linha \(index) (o GfMatrix indexa por linha).
        public subscript(index: Int) -> USDValue.Matrix3f.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for c in 0..<3 { v[c] = _storage[index * 3 + c] }
                return v
            }
            set { for c in 0..<3 { _storage[index * 3 + c] = newValue[c] } }
        }
        public subscript(column index: Int) -> USDValue.Matrix3f.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for r in 0..<3 { v[r] = _storage[r * 3 + index] }
                return v
            }
            set { for r in 0..<3 { _storage[r * 3 + index] = newValue[r] } }
        }
    }
}

extension USDValue.Matrix3f: Equatable {
    public static func == (lhs: USDValue.Matrix3f, rhs: USDValue.Matrix3f) -> Bool {
        for i in 0..<9 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Matrix3f: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<9 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Matrix3f: BitwiseCopyable {}

extension USDValue.Matrix3f: CustomStringConvertible {
    /// Como o operator<< do GfMatrix: "( (1, 0), (0, 1) )".
    public var description: String {
        var linhas: [String] = []
        for r in 0..<3 {
            var l: [String] = []
            for c in 0..<3 { l.append(_MOSV.numero(_storage[r * 3 + c])) }
            linhas.append(_MOSV.tupla(l))
        }
        return "( " + linhas.joined(separator: ", ") + " )"
    }
}

extension USDValue {
    @frozen public struct Matrix2d: Sendable {
        public typealias VectorType = InlineArray<2, Double>
        internal var _storage: InlineArray<4, Double>

        public init(_ m00: Double, _ m01: Double, _ m10: Double, _ m11: Double) {
            _storage = [m00, m01, m10, m11]
        }
        public init(diagonal s: Double) {
            _storage = InlineArray(repeating: 0)
            for i in 0..<2 { _storage[i * 2 + i] = s }
        }
        /// A linha \(index) (o GfMatrix indexa por linha).
        public subscript(index: Int) -> USDValue.Matrix2d.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for c in 0..<2 { v[c] = _storage[index * 2 + c] }
                return v
            }
            set { for c in 0..<2 { _storage[index * 2 + c] = newValue[c] } }
        }
        public subscript(column index: Int) -> USDValue.Matrix2d.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for r in 0..<2 { v[r] = _storage[r * 2 + index] }
                return v
            }
            set { for r in 0..<2 { _storage[r * 2 + index] = newValue[r] } }
        }
    }
}

extension USDValue.Matrix2d: Equatable {
    public static func == (lhs: USDValue.Matrix2d, rhs: USDValue.Matrix2d) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Matrix2d: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Matrix2d: BitwiseCopyable {}

extension USDValue.Matrix2d: CustomStringConvertible {
    /// Como o operator<< do GfMatrix: "( (1, 0), (0, 1) )".
    public var description: String {
        var linhas: [String] = []
        for r in 0..<2 {
            var l: [String] = []
            for c in 0..<2 { l.append(_MOSV.numero(_storage[r * 2 + c])) }
            linhas.append(_MOSV.tupla(l))
        }
        return "( " + linhas.joined(separator: ", ") + " )"
    }
}

extension USDValue {
    @frozen public struct Matrix2f: Sendable {
        public typealias VectorType = InlineArray<2, Float>
        internal var _storage: InlineArray<4, Float>

        public init(_ m00: Float, _ m01: Float, _ m10: Float, _ m11: Float) {
            _storage = [m00, m01, m10, m11]
        }
        public init(diagonal s: Float) {
            _storage = InlineArray(repeating: 0)
            for i in 0..<2 { _storage[i * 2 + i] = s }
        }
        /// A linha \(index) (o GfMatrix indexa por linha).
        public subscript(index: Int) -> USDValue.Matrix2f.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for c in 0..<2 { v[c] = _storage[index * 2 + c] }
                return v
            }
            set { for c in 0..<2 { _storage[index * 2 + c] = newValue[c] } }
        }
        public subscript(column index: Int) -> USDValue.Matrix2f.VectorType {
            get {
                var v = VectorType(repeating: 0)
                for r in 0..<2 { v[r] = _storage[r * 2 + index] }
                return v
            }
            set { for r in 0..<2 { _storage[r * 2 + index] = newValue[r] } }
        }
    }
}

extension USDValue.Matrix2f: Equatable {
    public static func == (lhs: USDValue.Matrix2f, rhs: USDValue.Matrix2f) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Matrix2f: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Matrix2f: BitwiseCopyable {}

extension USDValue.Matrix2f: CustomStringConvertible {
    /// Como o operator<< do GfMatrix: "( (1, 0), (0, 1) )".
    public var description: String {
        var linhas: [String] = []
        for r in 0..<2 {
            var l: [String] = []
            for c in 0..<2 { l.append(_MOSV.numero(_storage[r * 2 + c])) }
            linhas.append(_MOSV.tupla(l))
        }
        return "( " + linhas.joined(separator: ", ") + " )"
    }
}

extension USDValue {
    /// Como o GfQuat: a parte imaginária (i, j, k) e depois a real.
    @frozen public struct Quatf: Sendable {
        internal var _storage: InlineArray<4, Float>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(real: Float, imaginary: USDValue.Vec3f) {
            _storage = [imaginary[0], imaginary[1], imaginary[2], real]
        }
        public var real: Float {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var imaginary: USDValue.Vec3f {
            get { USDValue.Vec3f(_storage[0], _storage[1], _storage[2]) }
            set { _storage[0] = newValue[0]; _storage[1] = newValue[1]; _storage[2] = newValue[2] }
        }
        public static var zero: USDValue.Quatf { USDValue.Quatf() }
        public static var identity: USDValue.Quatf { USDValue.Quatf(real: 1, imaginary: USDValue.Vec3f()) }
    }
}

extension USDValue.Quatf: Equatable {
    public static func == (lhs: USDValue.Quatf, rhs: USDValue.Quatf) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Quatf: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Quatf: BitwiseCopyable {}

extension USDValue.Quatf: CustomStringConvertible {
    /// Como o operator<< do GfQuat: "(real, i, j, k)".
    public var description: String {
        _MOSV.tupla([_MOSV.numero(_storage[3]), _MOSV.numero(_storage[0]), _MOSV.numero(_storage[1]), _MOSV.numero(_storage[2])])
    }
}

extension USDValue {
    /// Como o GfQuat: a parte imaginária (i, j, k) e depois a real.
    @frozen public struct Quatd: Sendable {
        internal var _storage: InlineArray<4, Double>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(real: Double, imaginary: USDValue.Vec3d) {
            _storage = [imaginary[0], imaginary[1], imaginary[2], real]
        }
        public var real: Double {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var imaginary: USDValue.Vec3d {
            get { USDValue.Vec3d(_storage[0], _storage[1], _storage[2]) }
            set { _storage[0] = newValue[0]; _storage[1] = newValue[1]; _storage[2] = newValue[2] }
        }
        public static var zero: USDValue.Quatd { USDValue.Quatd() }
        public static var identity: USDValue.Quatd { USDValue.Quatd(real: 1, imaginary: USDValue.Vec3d()) }
    }
}

extension USDValue.Quatd: Equatable {
    public static func == (lhs: USDValue.Quatd, rhs: USDValue.Quatd) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Quatd: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Quatd: BitwiseCopyable {}

extension USDValue.Quatd: CustomStringConvertible {
    /// Como o operator<< do GfQuat: "(real, i, j, k)".
    public var description: String {
        _MOSV.tupla([_MOSV.numero(_storage[3]), _MOSV.numero(_storage[0]), _MOSV.numero(_storage[1]), _MOSV.numero(_storage[2])])
    }
}

#if arch(arm64)
extension USDValue {
    /// Como o GfQuat: a parte imaginária (i, j, k) e depois a real.
    @frozen public struct Quath: Sendable {
        internal var _storage: InlineArray<4, Float16>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(real: Float16, imaginary: USDValue.Vec3h) {
            _storage = [imaginary[0], imaginary[1], imaginary[2], real]
        }
        public var real: Float16 {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var imaginary: USDValue.Vec3h {
            get { USDValue.Vec3h(_storage[0], _storage[1], _storage[2]) }
            set { _storage[0] = newValue[0]; _storage[1] = newValue[1]; _storage[2] = newValue[2] }
        }
        public static var zero: USDValue.Quath { USDValue.Quath() }
        public static var identity: USDValue.Quath { USDValue.Quath(real: 1, imaginary: USDValue.Vec3h()) }
    }
}

extension USDValue.Quath: Equatable {
    public static func == (lhs: USDValue.Quath, rhs: USDValue.Quath) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Quath: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(Float(_storage[i])) }
    }
}

extension USDValue.Quath: BitwiseCopyable {}

extension USDValue.Quath: CustomStringConvertible {
    /// Como o operator<< do GfQuat: "(real, i, j, k)".
    public var description: String {
        _MOSV.tupla([_MOSV.numero(Float(_storage[3])), _MOSV.numero(Float(_storage[0])), _MOSV.numero(Float(_storage[1])), _MOSV.numero(Float(_storage[2]))])
    }
}
#endif

extension USDValue.Matrix4d: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Matrix4d {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Matrix4d> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Matrix4d>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Matrix4d>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Matrix4d>, at index: Int) -> USDValue.Matrix4d {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Matrix4d>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Matrix4d>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix4d>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Matrix4d>?) -> USDArray<USDValue.Matrix4d> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix4d>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Matrix4d>?) -> USDArray<USDValue.Matrix4d> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix4d>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.matrix4d.array }
}

extension USDValue.Matrix4d: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Matrix4d? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Matrix4d?) -> USDValue.Matrix4d {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Matrix4d?) -> USDValue.Matrix4d {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.matrix4d }
}

extension USDValue.Matrix4d: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Matrix4d? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Matrix4d) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Matrix4d? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Matrix4d) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Matrix4d? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Matrix4d) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Matrix4d? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Matrix4d) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Matrix4f: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Matrix4f {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Matrix4f> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Matrix4f>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Matrix4f>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Matrix4f>, at index: Int) -> USDValue.Matrix4f {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Matrix4f>) -> Int {
        array._mosElementos.count
    }
}

extension USDValue.Matrix3d: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Matrix3d {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Matrix3d> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Matrix3d>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Matrix3d>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Matrix3d>, at index: Int) -> USDValue.Matrix3d {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Matrix3d>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Matrix3d>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix3d>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Matrix3d>?) -> USDArray<USDValue.Matrix3d> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix3d>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Matrix3d>?) -> USDArray<USDValue.Matrix3d> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix3d>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.matrix3d.array }
}

extension USDValue.Matrix3d: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Matrix3d? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Matrix3d?) -> USDValue.Matrix3d {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Matrix3d?) -> USDValue.Matrix3d {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.matrix3d }
}

extension USDValue.Matrix3d: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Matrix3d? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Matrix3d) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Matrix3d? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Matrix3d) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Matrix3d? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Matrix3d) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Matrix3d? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Matrix3d) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Matrix3f: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Matrix3f {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Matrix3f> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Matrix3f>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Matrix3f>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Matrix3f>, at index: Int) -> USDValue.Matrix3f {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Matrix3f>) -> Int {
        array._mosElementos.count
    }
}

extension USDValue.Matrix2d: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Matrix2d {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Matrix2d> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Matrix2d>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Matrix2d>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Matrix2d>, at index: Int) -> USDValue.Matrix2d {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Matrix2d>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Matrix2d>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix2d>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Matrix2d>?) -> USDArray<USDValue.Matrix2d> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix2d>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Matrix2d>?) -> USDArray<USDValue.Matrix2d> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Matrix2d>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.matrix2d.array }
}

extension USDValue.Matrix2d: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Matrix2d? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Matrix2d?) -> USDValue.Matrix2d {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Matrix2d?) -> USDValue.Matrix2d {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.matrix2d }
}

extension USDValue.Matrix2d: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Matrix2d? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Matrix2d) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Matrix2d? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Matrix2d) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Matrix2d? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Matrix2d) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Matrix2d? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Matrix2d) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Matrix2f: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Matrix2f {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Matrix2f> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Matrix2f>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Matrix2f>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Matrix2f>, at index: Int) -> USDValue.Matrix2f {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Matrix2f>) -> Int {
        array._mosElementos.count
    }
}

extension USDValue.Quatf: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Quatf {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Quatf> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Quatf>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Quatf>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Quatf>, at index: Int) -> USDValue.Quatf {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Quatf>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Quatf>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quatf>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Quatf>?) -> USDArray<USDValue.Quatf> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quatf>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Quatf>?) -> USDArray<USDValue.Quatf> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quatf>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.quatf.array }
}

extension USDValue.Quatf: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Quatf? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Quatf?) -> USDValue.Quatf {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Quatf?) -> USDValue.Quatf {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.quatf }
}

extension USDValue.Quatf: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Quatf? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Quatf) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Quatf? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Quatf) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Quatf? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Quatf) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Quatf? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Quatf) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Quatd: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Quatd {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Quatd> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Quatd>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Quatd>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Quatd>, at index: Int) -> USDValue.Quatd {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Quatd>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Quatd>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quatd>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Quatd>?) -> USDArray<USDValue.Quatd> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quatd>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Quatd>?) -> USDArray<USDValue.Quatd> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quatd>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.quatd.array }
}

extension USDValue.Quatd: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Quatd? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Quatd?) -> USDValue.Quatd {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Quatd?) -> USDValue.Quatd {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.quatd }
}

extension USDValue.Quatd: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Quatd? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Quatd) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Quatd? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Quatd) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Quatd? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Quatd) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Quatd? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Quatd) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

#if arch(arm64)
extension USDValue.Quath: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Quath {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Quath> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Quath>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Quath>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Quath>, at index: Int) -> USDValue.Quath {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Quath>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Quath>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quath>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Quath>?) -> USDArray<USDValue.Quath> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quath>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Quath>?) -> USDArray<USDValue.Quath> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Quath>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.quath.array }
}
#endif

#if arch(arm64)
extension USDValue.Quath: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Quath? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Quath?) -> USDValue.Quath {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Quath?) -> USDValue.Quath {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.quath }
}
#endif

#if arch(arm64)
extension USDValue.Quath: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Quath? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Quath) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Quath? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Quath) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Quath? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Quath) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Quath? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Quath) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}
#endif

extension USDValue.Matrix4d: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self(diagonal: 1) }
    static var _mosNomeUSD: String { "matrix4d" }
}

extension USDValue.Matrix4f: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self(diagonal: 1) }
    static var _mosNomeUSD: String { "matrix4f" }
}

extension USDValue.Matrix3d: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self(diagonal: 1) }
    static var _mosNomeUSD: String { "matrix3d" }
}

extension USDValue.Matrix3f: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self(diagonal: 1) }
    static var _mosNomeUSD: String { "matrix3f" }
}

extension USDValue.Matrix2d: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self(diagonal: 1) }
    static var _mosNomeUSD: String { "matrix2d" }
}

extension USDValue.Matrix2f: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self(diagonal: 1) }
    static var _mosNomeUSD: String { "matrix2f" }
}

extension USDValue.Quatf: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "quatf" }
}

extension USDValue.Quatd: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "quatd" }
}

#if arch(arm64)
extension USDValue.Quath: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "quath" }
}
#endif
