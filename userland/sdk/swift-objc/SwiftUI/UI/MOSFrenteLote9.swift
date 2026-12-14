// mOS — formas retangulares com cantos (RoundedRectangularShape e o modificador de forma do contêiner), o colorEffect
// como VisualEffect, a interpolação de LocalizedStringResource numa LocalizedStringKey e a chave do traço ListItemTint.
public import Foundation
public import OpenCoreGraphicsShims
public import OpenSwiftUICore

// MARK: - formas retangulares com cantos

/// Os raios dos cantos de uma forma retangular: fixos ou concêntricos ao contêiner. O mOS desenha os concêntricos com o
/// raio mínimo pedido (ou nenhum).
@available(macOS 26.0, *)
public struct RoundedRectangularShapeCorners: Sendable, Hashable {
    let raio: CGFloat?
    let concentrico: Bool

    public static func fixed(_ radius: CGFloat) -> RoundedRectangularShapeCorners {
        RoundedRectangularShapeCorners(raio: radius, concentrico: false)
    }
    public static var concentric: RoundedRectangularShapeCorners {
        RoundedRectangularShapeCorners(raio: nil, concentrico: true)
    }
}

/// Uma forma retangular que sabe os raios dos próprios cantos.
@available(macOS 26.0, *)
public protocol RoundedRectangularShape: InsettableShape {
    typealias Corners = RoundedRectangularShapeCorners
    func corners(in size: CGSize?) -> Self.Corners?
}

@available(macOS 26.0, *)
extension Rectangle: RoundedRectangularShape {
    public func corners(in size: CGSize?) -> RoundedRectangularShapeCorners? { .fixed(0) }
}

@available(macOS 26.0, *)
extension RoundedRectangle: RoundedRectangularShape {
    public func corners(in size: CGSize?) -> RoundedRectangularShapeCorners? { .fixed(cornerSize.width) }
}

@available(macOS 26.0, *)
extension UnevenRoundedRectangle: RoundedRectangularShape {
    public func corners(in size: CGSize?) -> RoundedRectangularShapeCorners? { .fixed(cornerRadii.topLeading) }
}

@available(macOS 26.0, *)
extension Circle: RoundedRectangularShape {
    public func corners(in size: CGSize?) -> RoundedRectangularShapeCorners? {
        size.map { .fixed(min($0.width, $0.height) / 2) }
    }
}

@available(macOS 26.0, *)
extension Capsule: RoundedRectangularShape {
    public func corners(in size: CGSize?) -> RoundedRectangularShapeCorners? {
        size.map { .fixed(min($0.width, $0.height) / 2) }
    }
}

/// O modificador que o `containerShape(_:)` inline do SDK monta com uma forma retangular com cantos.
@available(macOS 26.0, *)
public struct _ContainerRoundedRectangularShapeModifier<Shape>: ViewModifier where Shape: RoundedRectangularShape {
    public var shape: Shape
    nonisolated public init(shape: Shape) { self.shape = shape }
    public func body(content: Content) -> some View { content.containerShape(shape) }
}

// MARK: - colorEffect como efeito visual

@available(macOS 14.0, *)
extension VisualEffect {
    public func colorEffect(_ shader: Shader, isEnabled: Bool = true) -> some VisualEffect { self }
}

// MARK: - LocalizedStringResource interpolado

@available(macOS 13.0, *)
extension LocalizedStringKey.StringInterpolation {
    public mutating func appendInterpolation(_ resource: LocalizedStringResource) {
        appendInterpolation(String(localized: resource))
    }
}

// MARK: - traço da cor de item de lista

@usableFromInline
struct ListItemTintTraitKey: _ViewTraitKey {
    @inlinable static var defaultValue: ListItemTint? { nil }
    @usableFromInline typealias Value = ListItemTint?
}
