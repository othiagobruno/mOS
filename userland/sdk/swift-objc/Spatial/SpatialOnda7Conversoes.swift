// mOS — overlay Swift do Spatial (onda 7): as conversões entre as duas precisões e entre os tipos e o simd.
import simd

// MARK: - auxiliares

extension ProjectiveTransform3D {
    @usableFromInline
    internal static func _toFloat(_ m: simd_double4x4) -> simd_float4x4 {
        let c = m.columns
        return simd_float4x4(columns: (SIMD4<Float>(c.0), SIMD4<Float>(c.1), SIMD4<Float>(c.2), SIMD4<Float>(c.3)))
    }

    @usableFromInline
    internal static func _toDouble(_ m: simd_float4x4) -> simd_double4x4 {
        let c = m.columns
        return simd_double4x4(columns: (SIMD4<Double>(c.0), SIMD4<Double>(c.1), SIMD4<Double>(c.2), SIMD4<Double>(c.3)))
    }
}

extension AffineTransform3D {
    @usableFromInline
    internal static func _toFloat(_ m: simd_double4x3) -> simd_float4x3 {
        let c = m.columns
        return simd_float4x3(columns: (SIMD3<Float>(c.0), SIMD3<Float>(c.1), SIMD3<Float>(c.2), SIMD3<Float>(c.3)))
    }

    @usableFromInline
    internal static func _toDouble(_ m: simd_float4x3) -> simd_double4x3 {
        let c = m.columns
        return simd_double4x3(columns: (SIMD3<Double>(c.0), SIMD3<Double>(c.1), SIMD3<Double>(c.2), SIMD3<Double>(c.3)))
    }

    @usableFromInline
    internal static func _truncate(_ m: simd_float4x4) -> simd_double4x3 {
        let c = m.columns
        return simd_double4x3(columns: (SIMD3<Double>(Double(c.0.x), Double(c.0.y), Double(c.0.z)),
                                        SIMD3<Double>(Double(c.1.x), Double(c.1.y), Double(c.1.z)),
                                        SIMD3<Double>(Double(c.2.x), Double(c.2.y), Double(c.2.z)),
                                        SIMD3<Double>(Double(c.3.x), Double(c.3.y), Double(c.3.z))))
    }
}

extension AffineTransform3DFloat {
    @usableFromInline
    internal static func _truncate(_ m: simd_double4x4) -> simd_float4x3 {
        let c = m.columns
        return simd_float4x3(columns: (SIMD3<Float>(Float(c.0.x), Float(c.0.y), Float(c.0.z)),
                                       SIMD3<Float>(Float(c.1.x), Float(c.1.y), Float(c.1.z)),
                                       SIMD3<Float>(Float(c.2.x), Float(c.2.y), Float(c.2.z)),
                                       SIMD3<Float>(Float(c.3.x), Float(c.3.y), Float(c.3.z))))
    }
}

// MARK: - Double a partir de Float

extension Angle2D {
    public init(_ angle: Angle2DFloat) { self.init(radians: Double(angle.radians)) }
}

extension RotationAxis3D {
    public init(_ axis: RotationAxis3DFloat) { self.init(vector: SIMD3<Double>(axis.vector)) }
    public init(_ xyz: simd_float3) { self.init(vector: SIMD3<Double>(xyz)) }
}

extension Point3D {
    public init(_ point: Point3DFloat) { self.init(vector: SIMD3<Double>(point.vector)) }
    public init(_ xyz: simd_float3) { self.init(vector: SIMD3<Double>(xyz)) }
}

extension Vector3D {
    public init(_ vector: Vector3DFloat) { self.init(vector: SIMD3<Double>(vector.vector)) }
    public init(_ xyz: simd_float3) { self.init(vector: SIMD3<Double>(xyz)) }
}

extension Size3D {
    public init(_ size: Size3DFloat) { self.init(vector: SIMD3<Double>(size.vector)) }
    public init(_ xyz: simd_float3) { self.init(vector: SIMD3<Double>(xyz)) }
}

extension Rect3D {
    public init(_ rect: Rect3DFloat) { self.init(origin: Point3D(rect.origin), size: Size3D(rect.size)) }

    public init(origin: simd_float3 = .zero, size: simd_float3) {
        self.init(origin: Point3D(vector: SIMD3<Double>(origin)), size: Size3D(vector: SIMD3<Double>(size)))
    }

    public init(center: simd_float3 = .zero, size: simd_float3) {
        self.init(center: Point3D(vector: SIMD3<Double>(center)), size: Size3D(vector: SIMD3<Double>(size)))
    }
}

extension Ray3D {
    public init(_ ray: Ray3DFloat) { self.init(origin: Point3D(ray.origin), direction: Vector3D(ray.direction)) }

    public init(origin: simd_float3 = .zero, direction: simd_float3) {
        self.init(origin: Point3D(vector: SIMD3<Double>(origin)), direction: Vector3D(vector: SIMD3<Double>(direction)))
    }
}

extension Rotation3D {
    public init(_ rotation: Rotation3DFloat) { self.init(vector: SIMD4<Double>(rotation.quaternion.vector)) }
    public init(_ quaternion: simd_quatf) { self.init(vector: SIMD4<Double>(quaternion.vector)) }
    public init(quaternion: simd_quatf) { self.init(vector: SIMD4<Double>(quaternion.vector)) }
}

extension Pose3D {
    public init(_ pose: Pose3DFloat) { self.init(position: Point3D(pose.position), rotation: Rotation3D(pose.rotation)) }

    public init(position: simd_float3 = .zero, rotation: simd_quatf) {
        self.init(position: Point3D(vector: SIMD3<Double>(position)), rotation: Rotation3D(rotation))
    }

    public init?(matrix: simd_float4x4) {
        self.init(ProjectiveTransform3D._toDouble(matrix))
    }
}

extension ScaledPose3D {
    public init(_ pose: ScaledPose3DFloat) {
        self.init(position: Point3D(pose.position), rotation: Rotation3D(pose.rotation), scale: Double(pose.scale))
    }

    public init(position: simd_float3 = .zero, rotation: simd_quatf, scale: Float = 1) {
        self.init(position: Point3D(vector: SIMD3<Double>(position)), rotation: Rotation3D(rotation), scale: Double(scale))
    }
}

extension AffineTransform3D {
    public init(_ transform: AffineTransform3DFloat) { self.init(matrix: AffineTransform3D._toDouble(transform.matrix)) }
    public init(matrix: simd_float4x3) { self.init(matrix: AffineTransform3D._toDouble(matrix)) }
    public init(_ matrix: simd_float4x3) { self.init(matrix: AffineTransform3D._toDouble(matrix)) }
    public init(truncating matrix: simd_float4x4) { self.init(matrix: AffineTransform3D._truncate(matrix)) }
}

extension ProjectiveTransform3D {
    public init(_ transform: ProjectiveTransform3DFloat) { self.init(matrix: ProjectiveTransform3D._toDouble(transform.matrix)) }
    public init(matrix: simd_float4x4) { self.init(matrix: ProjectiveTransform3D._toDouble(matrix)) }
    public init(_ matrix: simd_float4x4) { self.init(matrix: ProjectiveTransform3D._toDouble(matrix)) }
}

extension SphericalCoordinates3D {
    public init(_ coords: SphericalCoordinates3DFloat) {
        self.init(radius: Double(coords.radius), inclination: Angle2D(coords.inclination), azimuth: Angle2D(coords.azimuth))
    }
}

// MARK: - Float a partir de Double

extension Angle2DFloat {
    public init(_ angle: Angle2D) { self.init(radians: Float(angle.radians)) }
}

extension RotationAxis3DFloat {
    public init(_ axis: RotationAxis3D) { self.init(vector: SIMD3<Float>(axis.vector)) }
    public init(_ xyz: simd_double3) { self.init(vector: SIMD3<Float>(xyz)) }
}

extension Point3DFloat {
    public init(_ point: Point3D) { self.init(vector: SIMD3<Float>(point.vector)) }
    public init(_ xyz: simd_double3) { self.init(vector: SIMD3<Float>(xyz)) }
}

extension Vector3DFloat {
    public init(_ vector: Vector3D) { self.init(vector: SIMD3<Float>(vector.vector)) }
    public init(_ xyz: simd_double3) { self.init(vector: SIMD3<Float>(xyz)) }
}

extension Size3DFloat {
    public init(_ size: Size3D) { self.init(vector: SIMD3<Float>(size.vector)) }
    public init(_ xyz: simd_double3) { self.init(vector: SIMD3<Float>(xyz)) }
}

extension Rect3DFloat {
    public init(_ rect: Rect3D) { self.init(origin: Point3DFloat(rect.origin), size: Size3DFloat(rect.size)) }

    public init(origin: simd_double3 = .zero, size: simd_double3) {
        self.init(origin: Point3DFloat(vector: SIMD3<Float>(origin)), size: Size3DFloat(vector: SIMD3<Float>(size)))
    }

    public init(center: simd_double3 = .zero, size: simd_double3) {
        self.init(center: Point3DFloat(vector: SIMD3<Float>(center)), size: Size3DFloat(vector: SIMD3<Float>(size)))
    }
}

extension Ray3DFloat {
    public init(_ ray: Ray3D) { self.init(origin: Point3DFloat(ray.origin), direction: Vector3DFloat(ray.direction)) }
}

extension Rotation3DFloat {
    public init(_ rotation: Rotation3D) { self.init(vector: SIMD4<Float>(rotation.quaternion.vector)) }
    public init(_ quaternion: simd_quatd) { self.init(vector: SIMD4<Float>(quaternion.vector)) }
}

extension Pose3DFloat {
    public init(_ pose: Pose3D) { self.init(position: Point3DFloat(pose.position), rotation: Rotation3DFloat(pose.rotation)) }
}

extension ScaledPose3DFloat {
    public init(_ pose: ScaledPose3D) {
        self.init(position: Point3DFloat(pose.position), rotation: Rotation3DFloat(pose.rotation), scale: Float(pose.scale))
    }
}

extension AffineTransform3DFloat {
    public init(_ transform: AffineTransform3D) { self.init(matrix: AffineTransform3D._toFloat(transform.matrix)) }
    public init(_ matrix: simd_double4x3) { self.init(matrix: AffineTransform3D._toFloat(matrix)) }
    public init(truncating matrix: simd_double4x4) { self.init(matrix: AffineTransform3DFloat._truncate(matrix)) }
}

extension ProjectiveTransform3DFloat {
    public init(_ transform: ProjectiveTransform3D) { self.init(matrix: ProjectiveTransform3D._toFloat(transform.matrix)) }
    public init(_ matrix: simd_double4x4) { self.init(matrix: ProjectiveTransform3D._toFloat(matrix)) }
}

extension SphericalCoordinates3DFloat {
    public init(_ coords: SphericalCoordinates3D) {
        self.init(radius: Float(coords.radius), inclination: Angle2DFloat(coords.inclination),
                  azimuth: Angle2DFloat(coords.azimuth))
    }
}

// MARK: - simd a partir dos tipos

extension SIMD3 where Scalar == Float {
    public init(rotationAxis: RotationAxis3D) { self.init(rotationAxis.vector) }
    public init(point: Point3D) { self.init(point.vector) }
    public init(vector: Vector3D) { self.init(vector.vector) }
    public init(size: Size3D) { self.init(size.vector) }
    public init(_ rotationAxis: RotationAxis3D) { self.init(rotationAxis.vector) }
    public init(_ point: Point3D) { self.init(point.vector) }
    public init(_ vector: Vector3D) { self.init(vector.vector) }
    public init(_ size: Size3D) { self.init(size.vector) }
}

extension SIMD3 where Scalar == Double {
    public init(_ rotationAxis: RotationAxis3DFloat) { self.init(rotationAxis.vector) }
    public init(_ point: Point3DFloat) { self.init(point.vector) }
    public init(_ vector: Vector3DFloat) { self.init(vector.vector) }
    public init(_ size: Size3DFloat) { self.init(size.vector) }
}

extension simd_quatf {
    public init(rotation: Rotation3D) { self.init(vector: SIMD4<Float>(rotation.quaternion.vector)) }
    public init(_ rotation: Rotation3D) { self.init(vector: SIMD4<Float>(rotation.quaternion.vector)) }
}

extension simd_quatd {
    public init(_ rotation: Rotation3DFloat) { self.init(vector: SIMD4<Double>(rotation.quaternion.vector)) }
}

extension simd_float4x3 {
    public init(affineTransform: AffineTransform3D) { self = AffineTransform3D._toFloat(affineTransform.matrix) }
    public init(_ affineTransform: AffineTransform3D) { self = AffineTransform3D._toFloat(affineTransform.matrix) }
}

extension simd_double4x3 {
    public init(_ affineTransform: AffineTransform3DFloat) { self = AffineTransform3D._toDouble(affineTransform.matrix) }
}

extension simd_float4x4 {
    public init(projectiveTransform: ProjectiveTransform3D) { self = ProjectiveTransform3D._toFloat(projectiveTransform.matrix) }
    public init(affineTransform: AffineTransform3D) { self = ProjectiveTransform3D._toFloat(affineTransform.matrix4x4) }
    public init(pose: Pose3D) { self = ProjectiveTransform3D._toFloat(pose.matrix) }
    public init(_ projectiveTransform: ProjectiveTransform3D) { self = ProjectiveTransform3D._toFloat(projectiveTransform.matrix) }
    public init(_ affineTransform: AffineTransform3D) { self = ProjectiveTransform3D._toFloat(affineTransform.matrix4x4) }
    public init(_ pose: Pose3D) { self = ProjectiveTransform3D._toFloat(pose.matrix) }
}

extension simd_double4x4 {
    public init(_ projectiveTransform: ProjectiveTransform3DFloat) {
        self = ProjectiveTransform3D._toDouble(projectiveTransform.matrix)
    }

    public init(_ affineTransform: AffineTransform3DFloat) { self = ProjectiveTransform3D._toDouble(affineTransform.matrix4x4) }
    public init(_ pose: Pose3DFloat) { self = ProjectiveTransform3D._toDouble(pose.matrix) }
}

// MARK: - matrizes Float nos tipos Double

extension Pose3D {
    public init?(_ matrix: simd_float4x4) {
        self.init(ProjectiveTransform3D._toDouble(matrix))
    }
}

extension ScaledPose3D {
    public init?(_ matrix: simd_float4x4) {
        self.init(ProjectiveTransform3D._toDouble(matrix))
    }
}

extension AffineTransform3D {
    public init?(_ matrix: simd_float4x4) {
        self.init(ProjectiveTransform3D._toDouble(matrix))
    }

    public init?(matrix: simd_float4x4) {
        self.init(ProjectiveTransform3D._toDouble(matrix))
    }
}

// MARK: - cisalhamento dos tipos Float com o AxisWithFactors (fatores Double)

extension AxisWithFactorsFloat {
    @usableFromInline
    internal init(_ shear: AxisWithFactors) {
        switch shear {
        case .xAxis(let a, let b): self = .xAxis(yShearFactor: Float(a), zShearFactor: Float(b))
        case .yAxis(let a, let b): self = .yAxis(xShearFactor: Float(a), zShearFactor: Float(b))
        case .zAxis(let a, let b): self = .zAxis(xShearFactor: Float(a), yShearFactor: Float(b))
        }
    }

    @usableFromInline
    internal func _apply<T>(_ value: T, _ shearFunc: (T, Axis3D, Float, Float) -> T) -> T {
        switch self {
        case .xAxis(let a, let b): return shearFunc(value, .x, a, b)
        case .yAxis(let a, let b): return shearFunc(value, .y, a, b)
        case .zAxis(let a, let b): return shearFunc(value, .z, a, b)
        }
    }
}

extension Vector3DFloat {
    @usableFromInline
    internal func _shear(shearFunc: (Vector3DFloat, Axis3D, Float, Float) -> Vector3DFloat, shear: AxisWithFactors) -> Vector3DFloat {
        return AxisWithFactorsFloat(shear)._apply(self, shearFunc)
    }
}

extension Size3DFloat {
    @usableFromInline
    internal func _shear(shearFunc: (Size3DFloat, Axis3D, Float, Float) -> Size3DFloat, shear: AxisWithFactors) -> Size3DFloat {
        return AxisWithFactorsFloat(shear)._apply(self, shearFunc)
    }
}

extension Rect3DFloat {
    @usableFromInline
    internal func _shear(shearFunc: (Rect3DFloat, Axis3D, Float, Float) -> Rect3DFloat, shear: AxisWithFactors) -> Rect3DFloat {
        return AxisWithFactorsFloat(shear)._apply(self, shearFunc)
    }
}

extension AffineTransform3DFloat {
    @usableFromInline
    internal func _shear(shearFunc: (AffineTransform3DFloat, Axis3D, Float, Float) -> AffineTransform3DFloat,
                         shear: AxisWithFactors) -> AffineTransform3DFloat {
        return AxisWithFactorsFloat(shear)._apply(self, shearFunc)
    }
}
