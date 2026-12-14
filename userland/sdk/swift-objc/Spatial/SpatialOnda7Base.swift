// mOS — overlay Swift do Spatial (onda 7 da cobertura do SDK): protocolos, eixos e as conformidades dos tipos de
// precisão dupla. Os tipos SP* vêm de include/Spatial_mos.h com os layouts do SDK; a matemática está em
// SpatialOnda7Double.swift (e no SpatialOnda7Float.swift, gerado dele trocando Double por Float).
@_exported import Spatial
import Darwin
import simd

// MARK: - eixos

extension Axis3D: @unchecked Sendable {}

extension Axis3D {
    @inlinable public static var x: Axis3D { return Axis3D(rawValue: 0x0001) }
    @inlinable public static var y: Axis3D { return Axis3D(rawValue: 0x0002) }
    @inlinable public static var z: Axis3D { return Axis3D(rawValue: 0x0004) }
}

extension Axis3D: Hashable, Codable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(rawValue)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        self.init(rawValue: try c.decode(UInt32.self))
    }
}

public var x: Axis3D { return Axis3D(rawValue: 0x0001) }
public var y: Axis3D { return Axis3D(rawValue: 0x0002) }
public var z: Axis3D { return Axis3D(rawValue: 0x0004) }

public struct Dimension3DSet: OptionSet {
    public let rawValue: Int
    public static let x = Dimension3DSet(rawValue: 1 << 0)
    public static let y = Dimension3DSet(rawValue: 1 << 1)
    public static let z = Dimension3DSet(rawValue: 1 << 2)
    public static let all: Dimension3DSet = [.x, .y, .z]

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }
}

extension Dimension3DSet: @unchecked Sendable {}

// cisalhamento: o eixo que fica e os fatores das outras duas coordenadas (x' = x + fy * y ... no eixo y, etc.)
public enum AxisWithFactors {
    case xAxis(yShearFactor: Double, zShearFactor: Double)
    case yAxis(xShearFactor: Double, zShearFactor: Double)
    case zAxis(xShearFactor: Double, yShearFactor: Double)
}

public enum AxisWithFactorsFloat {
    case xAxis(yShearFactor: Float, zShearFactor: Float)
    case yAxis(xShearFactor: Float, zShearFactor: Float)
    case zAxis(xShearFactor: Float, yShearFactor: Float)
}

// MARK: - ângulos de Euler

extension EulerAngles {
    public typealias Order = __SPEulerAngleOrder

    public init(angles: simd_float3, order: EulerAngles.Order) {
        self.init(angles: SIMD3<Double>(Double(angles.x), Double(angles.y), Double(angles.z)), order: order)
    }

    public init(x: Angle2D, y: Angle2D, z: Angle2D, order: EulerAngles.Order) {
        self.init(angles: SIMD3<Double>(x.radians, y.radians, z.radians), order: order)
    }

    public init(_ x: Angle2D, _ y: Angle2D, _ z: Angle2D, order: EulerAngles.Order) {
        self.init(angles: SIMD3<Double>(x.radians, y.radians, z.radians), order: order)
    }
}

extension EulerAnglesFloat {
    public init(x: Angle2DFloat, y: Angle2DFloat, z: Angle2DFloat, order: EulerAngles.Order) {
        self.init(angles: SIMD3<Float>(x.radians, y.radians, z.radians), order: order)
    }
}

extension __SPEulerAngleOrder {
    public static var pitchYawRoll: __SPEulerAngleOrder { return __SPEulerAngleOrder(rawValue: 0x0001) }
    public static var xyz: __SPEulerAngleOrder { return __SPEulerAngleOrder(rawValue: 0x0001) }
    public static var zxy: __SPEulerAngleOrder { return __SPEulerAngleOrder(rawValue: 0x0002) }
}

extension __SPEulerAngleOrder: CustomStringConvertible {
    public var description: String {
        switch rawValue {
        case 0x0001: return "xyz"
        case 0x0002: return "zxy"
        default: return "unknown (\(rawValue))"
        }
    }
}

// MARK: - protocolos de precisão dupla

public protocol Primitive3D: Decodable, Encodable, Equatable {
    static var zero: Self { get }
    static var infinity: Self { get }
    var isZero: Bool { get }
    var isFinite: Bool { get }
    var isNaN: Bool { get }
    func applying(_ transform: AffineTransform3D) -> Self
    func applying(_ transform: ProjectiveTransform3D) -> Self
    func applying(_ pose: Pose3D) -> Self
    mutating func apply(_ transform: AffineTransform3D)
    mutating func apply(_ transform: ProjectiveTransform3D)
    mutating func apply(_ pose: Pose3D)
    func unapplying(_ transform: AffineTransform3D) -> Self
    mutating func unapply(_ transform: AffineTransform3D)
    func unapplying(_ transform: ProjectiveTransform3D) -> Self
    func unapplying(_ pose: Pose3D) -> Self
    mutating func unapply(_ transform: ProjectiveTransform3D)
    mutating func unapply(_ pose: Pose3D)
}

extension Primitive3D {
    public mutating func apply(_ transform: AffineTransform3D) {
        self = applying(transform)
    }

    public mutating func apply(_ transform: ProjectiveTransform3D) {
        self = applying(transform)
    }

    public mutating func apply(_ pose: Pose3D) {
        self = applying(pose)
    }

    public mutating func unapply(_ transform: AffineTransform3D) {
        self = unapplying(transform)
    }

    public mutating func unapply(_ transform: ProjectiveTransform3D) {
        self = unapplying(transform)
    }

    public mutating func unapply(_ pose: Pose3D) {
        self = unapplying(pose)
    }
}

public protocol Translatable3D {
    func translated(by size: Size3D) -> Self
    mutating func translate(by size: Size3D)
    func translated(by vector: Vector3D) -> Self
    mutating func translate(by vector: Vector3D)
}

extension Translatable3D {
    @inlinable public mutating func translate(by size: Size3D) {
        self = translated(by: size)
    }

    @inlinable public func translated(by vector: Vector3D) -> Self {
        return translated(by: Size3D(vector: vector.vector))
    }

    @inlinable public mutating func translate(by vector: Vector3D) {
        self = translated(by: Size3D(vector: vector.vector))
    }
}

public protocol Scalable3D {
    func scaledBy(x: Double, y: Double, z: Double) -> Self
    mutating func scaleBy(x: Double, y: Double, z: Double)
    func scaled(by size: Size3D) -> Self
    mutating func scale(by size: Size3D)
    func uniformlyScaled(by scale: Double) -> Self
    mutating func uniformlyScale(by scale: Double)
}

extension Scalable3D {
    public mutating func scaleBy(x: Double = 1, y: Double = 1, z: Double = 1) {
        self = scaledBy(x: x, y: y, z: z)
    }

    public mutating func scale(by scale: Size3D) {
        self = scaled(by: scale)
    }

    public mutating func uniformlyScale(by scale: Double) {
        self = uniformlyScaled(by: scale)
    }
}

public protocol Rotatable3D {
    func rotated(by rotation: Rotation3D) -> Self
    mutating func rotate(by rotation: Rotation3D)
    func rotated(by quaternion: simd_quatd) -> Self
    mutating func rotate(by quaternion: simd_quatd)
}

extension Rotatable3D {
    public mutating func rotate(by rotation: Rotation3D) {
        self = rotated(by: rotation)
    }

    public mutating func rotate(by rotation: simd_quatd) {
        self = rotated(by: rotation)
    }
}

@inlinable public func * <T>(lhs: Rotation3D, rhs: T) -> T where T: Rotatable3D {
    return rhs.rotated(by: lhs)
}

public protocol Shearable3D {
    func sheared(_ shear: AxisWithFactors) -> Self
    mutating func shear(_ shear: AxisWithFactors)
}

extension Shearable3D {
    public mutating func shear(_ shear: AxisWithFactors) {
        self = sheared(shear)
    }

    @usableFromInline
    internal func _shear(shearFunc: (Self, Axis3D, Double, Double) -> Self, shear: AxisWithFactors) -> Self {
        switch shear {
        case .xAxis(let a, let b): return shearFunc(self, .x, a, b)
        case .yAxis(let a, let b): return shearFunc(self, .y, a, b)
        case .zAxis(let a, let b): return shearFunc(self, .z, a, b)
        }
    }
}

public protocol Volumetric {
    var size: Size3D { get }
    func contains(_ other: Self) -> Bool
    func contains(point: Point3D) -> Bool
    func union(_ other: Self) -> Self
    func intersection(_ other: Self) -> Self?
    mutating func formIntersection(_ other: Self)
    mutating func formUnion(_ other: Self)
    func containsAny(of points: [Point3D]) -> Bool
    func contains(anyOf points: [Point3D]) -> Bool
}

extension Volumetric {
    // sem interseção o valor fica como estava, como no SDK
    public mutating func formIntersection(_ other: Self) {
        if let r = intersection(other) {
            self = r
        }
    }

    public mutating func formUnion(_ other: Self) {
        self = union(other)
    }
}

public protocol ProjectiveTransformable3D {
    func applying(_ transform: ProjectiveTransform3D) -> Self
}

public protocol ProjectiveTransformable3DFloat: ProjectiveTransformable3D {
    func applying(_ transform: ProjectiveTransform3DFloat) -> Self
}

extension ProjectiveTransformable3DFloat {
    public func applying(_ transform: ProjectiveTransform3D) -> Self {
        return applying(ProjectiveTransform3DFloat(transform))
    }
}

// MARK: - conformidades dos tipos de precisão dupla

extension Point3D: Primitive3D {}
extension Point3D: Rotatable3D {}
extension Point3D: Translatable3D {}
extension Point3D: ProjectiveTransformable3D {}

extension Vector3D: Primitive3D {}
extension Vector3D: Rotatable3D {}
extension Vector3D: Scalable3D {}
extension Vector3D: Shearable3D {}
extension Vector3D: ProjectiveTransformable3D {}

extension Size3D: Primitive3D {}
extension Size3D: Scalable3D {}
extension Size3D: Rotatable3D {}
extension Size3D: Shearable3D {}
extension Size3D: Volumetric {}

extension Rect3D: Primitive3D {}
extension Rect3D: Translatable3D {}
extension Rect3D: Scalable3D {}
extension Rect3D: Rotatable3D {}
extension Rect3D: Shearable3D {}
extension Rect3D: Volumetric {}
extension Rect3D: ProjectiveTransformable3D {}

extension Ray3D: Primitive3D {}
extension Ray3D: Translatable3D {}
extension Ray3D: Rotatable3D {}
extension Ray3D: ProjectiveTransformable3D {}

extension Rotation3D: Rotatable3D {}
extension Rotation3D: ProjectiveTransformable3D {
    // só a parte de rotação da transformação conta; sem rotação pura o valor fica como estava
    public func applying(_ transform: ProjectiveTransform3D) -> Rotation3D {
        guard let r = transform.rotation else { return self }
        return r * self
    }
}

extension Pose3D: Translatable3D {}
extension Pose3D: Rotatable3D {}
extension Pose3D: ProjectiveTransformable3D {
    public func applying(_ transform: ProjectiveTransform3D) -> Pose3D {
        let p = position.applying(transform)
        guard let r = transform.rotation else { return Pose3D(position: p, rotation: rotation) }
        return Pose3D(position: p, rotation: r * rotation)
    }
}

extension ScaledPose3D: Translatable3D {}
extension ScaledPose3D: Rotatable3D {}

extension AffineTransform3D: Shearable3D {}
extension AffineTransform3D: Scalable3D {}
extension AffineTransform3D: Rotatable3D {}
extension AffineTransform3D: Translatable3D {}
extension ProjectiveTransform3D: Shearable3D {}
extension ProjectiveTransform3D: Scalable3D {}
extension ProjectiveTransform3D: Rotatable3D {}
extension ProjectiveTransform3D: Translatable3D {}

extension SIMD3: ProjectiveTransformable3D, ProjectiveTransformable3DFloat where Scalar == Float {
    public func applying(_ transform: ProjectiveTransform3DFloat) -> simd_float3 {
        return Point3DFloat(vector: self).applying(transform).vector
    }
}

extension Rotation3DFloat: ProjectiveTransformable3DFloat {
    public func applying(_ transform: ProjectiveTransform3DFloat) -> Rotation3DFloat {
        guard let r = transform.rotation else { return self }
        return r * self
    }
}

extension Pose3DFloat: ProjectiveTransformable3DFloat {
    public func applying(_ transform: ProjectiveTransform3DFloat) -> Pose3DFloat {
        let p = position.applying(transform)
        guard let r = transform.rotation else { return Pose3DFloat(position: p, rotation: rotation) }
        return Pose3DFloat(position: p, rotation: r * rotation)
    }
}

extension Point3DFloat: ProjectiveTransformable3DFloat {}
extension Vector3DFloat: ProjectiveTransformable3DFloat {}
extension Rect3DFloat: ProjectiveTransformable3DFloat {}
extension Ray3DFloat: ProjectiveTransformable3DFloat {}
