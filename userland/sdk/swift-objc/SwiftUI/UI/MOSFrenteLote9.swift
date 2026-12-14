// mOS — formas retangulares com cantos (RoundedRectangularShape e o modificador de forma do contêiner), o colorEffect
// como VisualEffect, a interpolação de LocalizedStringResource numa LocalizedStringKey e a chave do traço ListItemTint.
public import Foundation
public import OpenCoreGraphicsShims
public import OpenSwiftUICore

// MARK: - formas retangulares com cantos

/// Os raios dos cantos de uma forma retangular, um Edge.Corner.Style por canto (fixo ou concêntrico ao contêiner),
/// como no SDK do macOS 26. O mOS desenha os concêntricos com o raio mínimo pedido (ou nenhum).
@available(macOS 26.0, *)
public struct RoundedRectangularShapeCorners: Sendable, Hashable, Animatable {
    public var topLeading: Edge.Corner.Style
    public var bottomLeading: Edge.Corner.Style
    public var topTrailing: Edge.Corner.Style
    public var bottomTrailing: Edge.Corner.Style

    public init(topLeading: Edge.Corner.Style = 0, topTrailing: Edge.Corner.Style = 0,
                bottomLeading: Edge.Corner.Style = 0, bottomTrailing: Edge.Corner.Style = 0) {
        self.topLeading = topLeading
        self.bottomLeading = bottomLeading
        self.topTrailing = topTrailing
        self.bottomTrailing = bottomTrailing
    }

    public init(all: Edge.Corner.Style) {
        self.init(topLeading: all, topTrailing: all, bottomLeading: all, bottomTrailing: all)
    }

    public static func fixed(_ radius: CGFloat) -> RoundedRectangularShapeCorners {
        RoundedRectangularShapeCorners(all: .fixed(radius))
    }

    public static var concentric: RoundedRectangularShapeCorners {
        RoundedRectangularShapeCorners(all: .concentric)
    }

    public static func concentric(minimum: Edge.Corner.Style? = nil) -> RoundedRectangularShapeCorners {
        RoundedRectangularShapeCorners(all: .concentric(minimum: minimum))
    }

    public subscript(corner: Edge.Corner) -> Edge.Corner.Style {
        switch corner {
        case .topLeading: topLeading
        case .topTrailing: topTrailing
        case .bottomLeading: bottomLeading
        case .bottomTrailing: bottomTrailing
        }
    }

    public var animatableData: RoundedRectangularShapeCorners.AnimatableData {
        get {
            AnimatableData(_cantos: [topLeading.animatableData, topTrailing.animatableData,
                                     bottomLeading.animatableData, bottomTrailing.animatableData])
        }
        set {
            let c = newValue._normalizado
            topLeading.animatableData = c[0]
            topTrailing.animatableData = c[1]
            bottomLeading.animatableData = c[2]
            bottomTrailing.animatableData = c[3]
        }
    }

    public struct AnimatableData: Equatable, VectorArithmetic, Sendable {
        internal var _cantos: [Edge.Corner.Style.AnimatableData]

        internal init(_cantos: [Edge.Corner.Style.AnimatableData]) { self._cantos = _cantos }

        internal var _normalizado: [Edge.Corner.Style.AnimatableData] {
            _cantos.count == 4 ? _cantos : Array(repeating: .zero, count: 4)
        }

        public mutating func scale(by rhs: Double) {
            _cantos = _normalizado.map { var c = $0; c.scale(by: rhs); return c }
        }
        public var magnitudeSquared: Double { _normalizado.reduce(0) { $0 + $1.magnitudeSquared } }
        public static var zero: RoundedRectangularShapeCorners.AnimatableData {
            AnimatableData(_cantos: Array(repeating: .zero, count: 4))
        }
        public static func + (lhs: RoundedRectangularShapeCorners.AnimatableData,
                              rhs: RoundedRectangularShapeCorners.AnimatableData) -> RoundedRectangularShapeCorners.AnimatableData {
            AnimatableData(_cantos: zip(lhs._normalizado, rhs._normalizado).map { $0 + $1 })
        }
        public static func - (lhs: RoundedRectangularShapeCorners.AnimatableData,
                              rhs: RoundedRectangularShapeCorners.AnimatableData) -> RoundedRectangularShapeCorners.AnimatableData {
            AnimatableData(_cantos: zip(lhs._normalizado, rhs._normalizado).map { $0 - $1 })
        }
        public static func == (a: RoundedRectangularShapeCorners.AnimatableData,
                               b: RoundedRectangularShapeCorners.AnimatableData) -> Bool {
            a._normalizado == b._normalizado
        }
    }

    public static func == (a: RoundedRectangularShapeCorners, b: RoundedRectangularShapeCorners) -> Bool {
        a.topLeading == b.topLeading && a.topTrailing == b.topTrailing
            && a.bottomLeading == b.bottomLeading && a.bottomTrailing == b.bottomTrailing
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(topLeading)
        hasher.combine(topTrailing)
        hasher.combine(bottomLeading)
        hasher.combine(bottomTrailing)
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
    public func corners(in size: CGSize?) -> RoundedRectangularShapeCorners? {
        RoundedRectangularShapeCorners(topLeading: .fixed(cornerRadii.topLeading), topTrailing: .fixed(cornerRadii.topTrailing),
                                       bottomLeading: .fixed(cornerRadii.bottomLeading), bottomTrailing: .fixed(cornerRadii.bottomTrailing))
    }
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
