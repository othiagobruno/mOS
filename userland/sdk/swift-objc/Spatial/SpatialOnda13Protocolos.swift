// mOS — overlay Swift do Spatial (onda 13 da cobertura do SDK): a família de protocolos genéricos do macOS 26
// (SpatialTypeProtocol e os *3DProtocol com o tipo escalar como associado) e as conformidades de todos os tipos de
// precisão simples e dupla. As testemunhas são os métodos concretos de SpatialOnda7Double.swift e
// SpatialOnda7Float.swift; aqui só ficam as declarações e as implementações padrão de precisão simples que o SDK põe
// nas extensões `where Scalar == Float` (os tipos de precisão dupla trazem as suas versões mutáveis dos protocolos
// antigos Translatable3D, Scalable3D etc.).
import simd

// MARK: - protocolo base

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol SpatialTypeProtocol<Scalar>: Decodable, Encodable, Equatable {
    associatedtype Scalar: Numeric where Self.Scalar == Self.AffineTransform.Scalar,
        Self.AffineTransform.Scalar == Self.Point.Scalar, Self.Point.Scalar == Self.Pose.Scalar,
        Self.Pose.Scalar == Self.ProjectiveTransform.Scalar, Self.ProjectiveTransform.Scalar == Self.Rect.Scalar,
        Self.Rect.Scalar == Self.Rotation.Scalar, Self.Rotation.Scalar == Self.Size.Scalar,
        Self.Size.Scalar == Self.Vector.Scalar
    associatedtype AffineTransform: Transform3DProtocol
    associatedtype ProjectiveTransform: Transform3DProtocol
    associatedtype Pose: Rotatable3DProtocol, Translatable3DProtocol
    associatedtype Rect: Primitive3DProtocol
    associatedtype Vector: Primitive3DProtocol
    associatedtype Point: Primitive3DProtocol
    associatedtype Size: Primitive3DProtocol
    associatedtype Rotation: Rotatable3DProtocol
    associatedtype Quaternion
    associatedtype AxisEnumeration
}

// MARK: - primitivas

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol Primitive3DProtocol<Scalar>: Rotatable3DProtocol {
    static var zero: Self { get }
    static var infinity: Self { get }
    var isZero: Bool { get }
    var isFinite: Bool { get }
    var isNaN: Bool { get }
    func applying(_ transform: Self.AffineTransform) -> Self
    func applying(_ transform: Self.ProjectiveTransform) -> Self
    func applying(_ pose: Self.Pose) -> Self
    mutating func apply(_ transform: Self.AffineTransform)
    mutating func apply(_ transform: Self.ProjectiveTransform)
    mutating func apply(_ pose: Self.Pose)
    func unapplying(_ transform: Self.AffineTransform) -> Self
    mutating func unapply(_ transform: Self.AffineTransform)
    func unapplying(_ transform: Self.ProjectiveTransform) -> Self
    func unapplying(_ pose: Self.Pose) -> Self
    mutating func unapply(_ transform: Self.ProjectiveTransform)
    mutating func unapply(_ pose: Self.Pose)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Primitive3DProtocol where Self.Scalar == Float {
    public mutating func apply(_ transform: Self.AffineTransform) {
        self = applying(transform)
    }

    public mutating func apply(_ transform: Self.ProjectiveTransform) {
        self = applying(transform)
    }

    public mutating func apply(_ pose: Self.Pose) {
        self = applying(pose)
    }

    public mutating func unapply(_ transform: Self.AffineTransform) {
        self = unapplying(transform)
    }

    public mutating func unapply(_ transform: Self.ProjectiveTransform) {
        self = unapplying(transform)
    }

    public mutating func unapply(_ pose: Self.Pose) {
        self = unapplying(pose)
    }
}

// MARK: - restrição a um retângulo

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol ClampableWithinRectProtocol<Scalar>: SpatialTypeProtocol {
    func clamped(to rect: Self.Rect) -> Self
    mutating func clamp(to rect: Self.Rect)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension ClampableWithinRectProtocol where Self.Scalar == Float {
    @inlinable public mutating func clamp(to rect: Self.Rect) {
        self = clamped(to: rect)
    }
}

// MARK: - translação

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol Translatable3DProtocol<Scalar>: SpatialTypeProtocol {
    func translated(by vector: Self.Vector) -> Self
    mutating func translate(by vector: Self.Vector)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Translatable3DProtocol where Self.Scalar == Float {
    // os tipos do módulo têm a versão concreta, que é a testemunha; esta só repassa ao requisito
    @inlinable public func translated(by vector: Self.Vector) -> Self {
        return _translatedRequisito(self, vector)
    }

    @inlinable public mutating func translate(by vector: Self.Vector) {
        self = _translatedRequisito(self, vector)
    }
}

// chamada pelo requisito do protocolo (não pela extensão): sempre cai na testemunha do tipo
@inlinable @inline(__always)
internal func _translatedRequisito<T: Translatable3DProtocol>(_ valor: T, _ v: T.Vector) -> T {
    return valor.translated(by: v)
}

// MARK: - escala

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol Scalable3DProtocol<Scalar>: SpatialTypeProtocol {
    func scaledBy(x: Self.Scalar, y: Self.Scalar, z: Self.Scalar) -> Self
    mutating func scaleBy(x: Self.Scalar, y: Self.Scalar, z: Self.Scalar)
    func scaled(by size: Self.Size) -> Self
    mutating func scale(by size: Self.Size)
    func uniformlyScaled(by scale: Self.Scalar) -> Self
    mutating func uniformlyScale(by scale: Self.Scalar)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Scalable3DProtocol where Self.Scalar == Float {
    public mutating func scaleBy(x: Self.Scalar = 1, y: Self.Scalar = 1, z: Self.Scalar = 1) {
        self = scaledBy(x: x, y: y, z: z)
    }

    public mutating func scale(by scale: Self.Size) {
        self = scaled(by: scale)
    }

    public mutating func uniformlyScale(by scale: Self.Scalar) {
        self = uniformlyScaled(by: scale)
    }
}

// MARK: - rotação

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol Rotatable3DProtocol<Scalar>: SpatialTypeProtocol {
    func rotated(by rotation: Self.Rotation) -> Self
    mutating func rotate(by rotation: Self.Rotation)
    func rotated(by quaternion: Self.Quaternion) -> Self
    mutating func rotate(by quaternion: Self.Quaternion)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Rotatable3DProtocol where Self.Scalar == Float {
    public mutating func rotate(by rotation: Self.Rotation) {
        self = rotated(by: rotation)
    }

    public mutating func rotate(by rotation: Self.Quaternion) {
        self = rotated(by: rotation)
    }

    @inlinable public static func * (lhs: Self.Rotation, rhs: Self) -> Self {
        return rhs.rotated(by: lhs)
    }
}

// MARK: - cisalhamento

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol Shearable3DProtocol<Scalar>: SpatialTypeProtocol {
    func sheared(_ shear: Self.AxisEnumeration) -> Self
    mutating func shear(_ shear: Self.AxisEnumeration)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Shearable3DProtocol where Self.Scalar == Float {
    public mutating func shear(_ shear: Self.AxisEnumeration) {
        self = sheared(shear)
    }

    // desmonta o eixo com os dois fatores e chama a função de cisalhamento com (eixo, fator 1, fator 2)
    @usableFromInline
    internal func _shear(shearFunc: (Self, Axis3D, Float, Float) -> Self, shear: AxisWithFactorsFloat) -> Self {
        switch shear {
        case let .xAxis(yShearFactor, zShearFactor):
            return shearFunc(self, .x, yShearFactor, zShearFactor)
        case let .yAxis(xShearFactor, zShearFactor):
            return shearFunc(self, .y, xShearFactor, zShearFactor)
        case let .zAxis(xShearFactor, yShearFactor):
            return shearFunc(self, .z, xShearFactor, yShearFactor)
        }
    }
}

// MARK: - transformações

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol Transform3DProtocol: SpatialTypeProtocol {
    init(shear: Self.AxisEnumeration)
    init(scale: Self.Size)
    init(rotation: Self.Rotation)
    init(translation: Self.Vector)
    init(scale: Self.Size, rotation: Self.Rotation, translation: Self.Vector)
    var isIdentity: Bool { get }
    static var identity: Self { get }
    var isTranslation: Bool { get }
    var isUniform: Bool { get }
    func isUniform(overDimensions: Dimension3DSet) -> Bool
    var isRectilinear: Bool { get }
    func concatenating(_ transform: Self) -> Self
    var inverse: Self? { get }
    func isApproximatelyEqual(to other: Self, tolerance: Self.Scalar) -> Bool
    var translation: Self.Vector { get set }
    var rotation: Self.Rotation? { get }
    mutating func flip(along axis: Axis3D)
    func flipped(along axis: Axis3D) -> Self
}

// MARK: - volumes

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol VolumetricProtocol<Scalar>: SpatialTypeProtocol {
    var size: Self.Size { get }
    func contains(_ other: Self) -> Bool
    func contains(point: Self.Point) -> Bool
    func union(_ other: Self) -> Self
    func intersection(_ other: Self) -> Self?
    mutating func formIntersection(_ other: Self)
    mutating func formUnion(_ other: Self)
    func contains(anyOf points: [Self.Point]) -> Bool
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension VolumetricProtocol where Self.Scalar == Float {
    // sem interseção o valor fica como estava (o mesmo que os tipos de precisão dupla fazem)
    public mutating func formIntersection(_ other: Self) {
        if let i = intersection(other) {
            self = i
        }
    }

    public mutating func formUnion(_ other: Self) {
        self = union(other)
    }
}

// MARK: - conformidades (tipos associados de cada precisão)

extension AffineTransform3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Point3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Ray3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Vector3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Size3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Rect3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Pose3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension ProjectiveTransform3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension ScaledPose3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension Rotation3DFloat: SpatialTypeProtocol {
    public typealias Scalar = Float
    public typealias AffineTransform = AffineTransform3DFloat
    public typealias ProjectiveTransform = ProjectiveTransform3DFloat
    public typealias Pose = Pose3DFloat
    public typealias Rect = Rect3DFloat
    public typealias Vector = Vector3DFloat
    public typealias Point = Point3DFloat
    public typealias Size = Size3DFloat
    public typealias Rotation = Rotation3DFloat
    public typealias Quaternion = simd_quatf
    public typealias AxisEnumeration = AxisWithFactorsFloat
}

extension AffineTransform3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Point3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Ray3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Vector3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Size3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Rect3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Pose3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension ProjectiveTransform3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension ScaledPose3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Rotation3D: SpatialTypeProtocol {
    public typealias Scalar = Double
    public typealias AffineTransform = AffineTransform3D
    public typealias ProjectiveTransform = ProjectiveTransform3D
    public typealias Pose = Pose3D
    public typealias Rect = Rect3D
    public typealias Vector = Vector3D
    public typealias Point = Point3D
    public typealias Size = Size3D
    public typealias Rotation = Rotation3D
    public typealias Quaternion = simd_quatd
    public typealias AxisEnumeration = AxisWithFactors
}

extension Point3DFloat: Primitive3DProtocol {}
extension Ray3DFloat: Primitive3DProtocol {}
extension Vector3DFloat: Primitive3DProtocol {}
extension Size3DFloat: Primitive3DProtocol {}
extension Rect3DFloat: Primitive3DProtocol {}
extension Point3D: Primitive3DProtocol {}
extension Ray3D: Primitive3DProtocol {}
extension Vector3D: Primitive3DProtocol {}
extension Size3D: Primitive3DProtocol {}
extension Rect3D: Primitive3DProtocol {}

extension Point3DFloat: ClampableWithinRectProtocol {}
extension Point3D: ClampableWithinRectProtocol {}

extension Point3DFloat: Translatable3DProtocol {}
extension Pose3DFloat: Translatable3DProtocol {}
extension Ray3DFloat: Translatable3DProtocol {}
extension Rect3DFloat: Translatable3DProtocol {}
extension AffineTransform3DFloat: Translatable3DProtocol {}
extension ProjectiveTransform3DFloat: Translatable3DProtocol {}
extension ScaledPose3DFloat: Translatable3DProtocol {}
extension Point3D: Translatable3DProtocol {}
extension Pose3D: Translatable3DProtocol {}
extension Ray3D: Translatable3DProtocol {}
extension Rect3D: Translatable3DProtocol {}
extension AffineTransform3D: Translatable3DProtocol {}
extension ProjectiveTransform3D: Translatable3DProtocol {}
extension ScaledPose3D: Translatable3DProtocol {}

extension Vector3DFloat: Scalable3DProtocol {}
extension Rect3DFloat: Scalable3DProtocol {}
extension Size3DFloat: Scalable3DProtocol {}
extension AffineTransform3DFloat: Scalable3DProtocol {}
extension ProjectiveTransform3DFloat: Scalable3DProtocol {}
extension Vector3D: Scalable3DProtocol {}
extension Rect3D: Scalable3DProtocol {}
extension Size3D: Scalable3DProtocol {}
extension AffineTransform3D: Scalable3DProtocol {}
extension ProjectiveTransform3D: Scalable3DProtocol {}

extension Point3DFloat: Rotatable3DProtocol {}
extension Vector3DFloat: Rotatable3DProtocol {}
extension Rotation3DFloat: Rotatable3DProtocol {}
extension Size3DFloat: Rotatable3DProtocol {}
extension Rect3DFloat: Rotatable3DProtocol {}
extension Pose3DFloat: Rotatable3DProtocol {}
extension ScaledPose3DFloat: Rotatable3DProtocol {}
extension Ray3DFloat: Rotatable3DProtocol {}
extension AffineTransform3DFloat: Rotatable3DProtocol {}
extension ProjectiveTransform3DFloat: Rotatable3DProtocol {}
extension Point3D: Rotatable3DProtocol {}
extension Vector3D: Rotatable3DProtocol {}
extension Rotation3D: Rotatable3DProtocol {}
extension Size3D: Rotatable3DProtocol {}
extension Rect3D: Rotatable3DProtocol {}
extension Pose3D: Rotatable3DProtocol {}
extension ScaledPose3D: Rotatable3DProtocol {}
extension Ray3D: Rotatable3DProtocol {}
extension AffineTransform3D: Rotatable3DProtocol {}
extension ProjectiveTransform3D: Rotatable3DProtocol {}

extension AffineTransform3DFloat: Shearable3DProtocol {}
extension ProjectiveTransform3DFloat: Shearable3DProtocol {}
extension AffineTransform3D: Shearable3DProtocol {}
extension ProjectiveTransform3D: Shearable3DProtocol {}

extension AffineTransform3DFloat: Transform3DProtocol {}
extension ProjectiveTransform3DFloat: Transform3DProtocol {}
extension AffineTransform3D: Transform3DProtocol {}
extension ProjectiveTransform3D: Transform3DProtocol {}

extension Size3DFloat: VolumetricProtocol {}
extension Rect3DFloat: VolumetricProtocol {}
extension Size3D: VolumetricProtocol {}
extension Rect3D: VolumetricProtocol {}

