// mOS — overlay Swift do Spatial (onda 13): espaços de coordenadas (CoordinateSpace3D e a variante de precisão
// simples), o espaço de referência do mundo e a conversão de valores entre espaços.
//
// Regras medidas contra o Spatial do macOS 27.2 no host:
// - `x.transform(from: y)` devolve a matriz que leva coordenadas de y para x (x ← y);
// - cada espaço sobe pela cadeia de `ancestorSpace` até a raiz (o espaço sem ancestral); a transformação da raiz
//   não entra na conta. Dois espaços de tipos diferentes só se convertem quando a raiz das duas cadeias é do mesmo
//   tipo; dois espaços do mesmo tipo (a versão com `Self`) só quando a raiz é o espaço do mundo. Fora disso o erro
//   é `noSharedAncestor`; uma matriz singular no caminho dá `nonInvertibleTransform`;
// - os erros de `ancestorFromSpaceTransform()` passam adiante.
import simd

// erros da conversão entre espaços (o tipo do SDK não é público; o nome e os casos são os que o macOS mostra)
internal enum SpatialCoordinateConversionError: Error {
    case noSharedAncestor
    case nonInvertibleTransform
}

// MARK: - protocolos

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol CoordinateSpace3D {
    associatedtype AncestorCoordinateSpace: CoordinateSpace3D
    var ancestorSpace: Self.AncestorCoordinateSpace? { get }
    func ancestorFromSpaceTransform() throws -> ProjectiveTransform3D
    func transform(from targetCoordinateSpace: Self) throws -> ProjectiveTransform3D
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol CoordinateSpace3DFloat: CoordinateSpace3D where Self.AncestorCoordinateSpace: CoordinateSpace3DFloat {
    func ancestorFromSpaceTransformFloat() throws -> ProjectiveTransform3DFloat
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public protocol CoordinateSpaceValue3D<Value> {
    associatedtype Value: ProjectiveTransformable3D
    func resolve<Space>(in otherSpace: Space) throws -> Self.Value where Space: CoordinateSpace3D
}

// MARK: - cadeia até a raiz

// raiz←espaço em precisão dupla e o tipo da raiz; a transformação da raiz não entra
internal func _spatialCadeia<S: CoordinateSpace3D>(_ espaco: S) throws -> (m: simd_double4x4, raiz: Any.Type) {
    guard let ancestral = espaco.ancestorSpace else {
        return (matrix_identity_double4x4, S.self)
    }
    let local = try espaco.ancestorFromSpaceTransform().matrix
    let acima = try _spatialCadeia(ancestral)
    return (simd_mul(acima.m, local), acima.raiz)
}

internal func _spatialCadeiaFloat<S: CoordinateSpace3DFloat>(_ espaco: S) throws -> (m: simd_float4x4, raiz: Any.Type) {
    guard let ancestral = espaco.ancestorSpace else {
        return (matrix_identity_float4x4, S.self)
    }
    let local = try espaco.ancestorFromSpaceTransformFloat().matrix
    let acima = try _spatialCadeiaFloat(ancestral)
    return (simd_mul(acima.m, local), acima.raiz)
}

// x←y = (raiz←x)⁻¹ · (raiz←y)
internal func _spatialCompor(_ x: (m: simd_double4x4, raiz: Any.Type), _ y: (m: simd_double4x4, raiz: Any.Type))
    throws -> ProjectiveTransform3D
{
    guard x.raiz == y.raiz else {
        throw SpatialCoordinateConversionError.noSharedAncestor
    }
    guard let inv = ProjectiveTransform3D._inverse(x.m) else {
        throw SpatialCoordinateConversionError.nonInvertibleTransform
    }
    return ProjectiveTransform3D(matrix: simd_mul(inv, y.m))
}

// MARK: - transformações e conversões

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension CoordinateSpace3D {
    public func transform(from target: Self) throws -> ProjectiveTransform3D {
        let x = try _spatialCadeia(self)
        let y = try _spatialCadeia(target)
        guard x.raiz == WorldReferenceCoordinateSpace.self else {
            throw SpatialCoordinateConversionError.noSharedAncestor
        }
        return try _spatialCompor(x, y)
    }

    public func transform<Space>(from target: Space) throws -> ProjectiveTransform3D where Space: CoordinateSpace3D {
        if let mesmo = target as? Self {
            return try transform(from: mesmo)
        }
        let x = try _spatialCadeia(self)
        let y = try _spatialCadeia(target)
        return try _spatialCompor(x, y)
    }

    public func convert<T, Space>(value: T, to targetCoordinateSpace: Space) throws -> T
    where T: ProjectiveTransformable3D, Space: CoordinateSpace3D {
        return value.applying(try targetCoordinateSpace.transform(from: self))
    }

    public func convert<T, Space>(value: T, from sourceCoordinateSpace: Space) throws -> T
    where T: ProjectiveTransformable3D, Space: CoordinateSpace3D {
        return value.applying(try transform(from: sourceCoordinateSpace))
    }

    public func convert<T>(value: T, to targetCoordinateSpace: Self) throws -> T where T: ProjectiveTransformable3D {
        return value.applying(try targetCoordinateSpace.transform(from: self))
    }

    public func convert<T>(value: T, from targetCoordinateSpace: Self) throws -> T where T: ProjectiveTransformable3D {
        return value.applying(try transform(from: targetCoordinateSpace))
    }

    // espaço derivado: o ancestral é este espaço e a transformação vem da função
    public func transformSpace(_ baseFromMapTransform: @escaping (Self) -> ProjectiveTransform3D)
        -> some CoordinateSpace3D
    {
        return MappedCoordinateSpace3D(base: self, baseFromMap: baseFromMapTransform)
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension CoordinateSpace3DFloat {
    public func ancestorFromSpaceTransform() throws -> ProjectiveTransform3D {
        return ProjectiveTransform3D(try ancestorFromSpaceTransformFloat())
    }

    public func transform<Space>(from target: Space) throws -> ProjectiveTransform3DFloat
    where Space: CoordinateSpace3DFloat {
        if let mesmo = target as? Self {
            return ProjectiveTransform3DFloat(try transform(from: mesmo))
        }
        let x = try _spatialCadeiaFloat(self)
        let y = try _spatialCadeiaFloat(target)
        guard x.raiz == y.raiz else {
            throw SpatialCoordinateConversionError.noSharedAncestor
        }
        guard let inv = ProjectiveTransform3DFloat._inverse(x.m) else {
            throw SpatialCoordinateConversionError.nonInvertibleTransform
        }
        return ProjectiveTransform3DFloat(matrix: simd_mul(inv, y.m))
    }

    public func convert<T, Space>(value: T, to targetCoordinateSpace: Space) throws -> T
    where T: ProjectiveTransformable3DFloat, Space: CoordinateSpace3DFloat {
        let t: ProjectiveTransform3DFloat = try targetCoordinateSpace.transform(from: self)
        return value.applying(t)
    }

    public func convert<T, Space>(value: T, from sourceCoordinateSpace: Space) throws -> T
    where T: ProjectiveTransformable3DFloat, Space: CoordinateSpace3DFloat {
        let t: ProjectiveTransform3DFloat = try transform(from: sourceCoordinateSpace)
        return value.applying(t)
    }

    public func transformSpace(_ baseFromMapTransform: @escaping (Self) -> ProjectiveTransform3DFloat)
        -> some CoordinateSpace3DFloat
    {
        return MappedCoordinateSpace3DFloat(base: self, baseFromMap: baseFromMapTransform)
    }
}

// MARK: - espaços derivados por transformSpace

internal struct MappedCoordinateSpace3D<Base: CoordinateSpace3D>: CoordinateSpace3D {
    let base: Base
    let baseFromMap: (Base) -> ProjectiveTransform3D

    var ancestorSpace: Base? {
        return base
    }

    func ancestorFromSpaceTransform() throws -> ProjectiveTransform3D {
        return baseFromMap(base)
    }
}

internal struct MappedCoordinateSpace3DFloat<Base: CoordinateSpace3DFloat>: CoordinateSpace3DFloat {
    let base: Base
    let baseFromMap: (Base) -> ProjectiveTransform3DFloat

    var ancestorSpace: Base? {
        return base
    }

    func ancestorFromSpaceTransformFloat() throws -> ProjectiveTransform3DFloat {
        return baseFromMap(base)
    }
}

// MARK: - mundo

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public struct WorldReferenceCoordinateSpace: CoordinateSpace3D {
    public typealias AncestorCoordinateSpace = Never

    // sem inicializador público, como no SDK: o valor vem de `.worldReference`
    internal init() {}

    public var ancestorSpace: Never? {
        return nil
    }

    public func ancestorFromSpaceTransform() throws -> ProjectiveTransform3D {
        return ProjectiveTransform3D(matrix: matrix_identity_double4x4)
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension WorldReferenceCoordinateSpace: CoordinateSpace3DFloat {
    public func ancestorFromSpaceTransformFloat() throws -> ProjectiveTransform3DFloat {
        return ProjectiveTransform3DFloat(matrix: matrix_identity_float4x4)
    }
}

// Never fecha a cadeia de ancestrais: não há valor, então os corpos nunca rodam
@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Never: CoordinateSpace3D, CoordinateSpace3DFloat {
    public typealias AncestorCoordinateSpace = Never

    public var ancestorSpace: Never? {
        switch self {}
    }

    public func ancestorFromSpaceTransform() throws -> ProjectiveTransform3D {
        switch self {}
    }

    public func ancestorFromSpaceTransformFloat() throws -> ProjectiveTransform3DFloat {
        switch self {}
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension CoordinateSpace3D where Self == WorldReferenceCoordinateSpace {
    public static var worldReference: WorldReferenceCoordinateSpace {
        return WorldReferenceCoordinateSpace()
    }
}
