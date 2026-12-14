// ABI do SwiftUICore (fatia 3): nomes que os .tbd do MacOSX.sdk exportam e o core do mOS não tinha.
// As assinaturas saem do swiftinterface do SDK; os corpos são do mOS.
public import Foundation

// MARK: - ButtonSizing

/// Como um botão ocupa o espaço oferecido: automático, esticado ou do tamanho do conteúdo.
@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public struct ButtonSizing: Hashable, Sendable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static var automatic: ButtonSizing { ButtonSizing(_tipo: 0) }
    public static var flexible: ButtonSizing { ButtonSizing(_tipo: 1) }
    public static var fitted: ButtonSizing { ButtonSizing(_tipo: 2) }

    public static func == (a: ButtonSizing, b: ButtonSizing) -> Bool { a._tipo == b._tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_tipo) }
}

// MARK: - _ShapeSubtraction

/// A forma da esquerda menos a da direita (o que `Shape.subtracting(_:eoFill:)` devolve).
@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
@frozen public struct _ShapeSubtraction<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline
    internal var lhs: T
    @usableFromInline
    internal var rhs: U
    @usableFromInline
    internal var eoFill: Bool

    @usableFromInline
    internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    nonisolated public func path(in r: CGRect) -> Path {
        lhs.path(in: r).subtracting(rhs.path(in: r), eoFill: eoFill)
    }

    nonisolated public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        lhs.sizeThatFits(p)
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    nonisolated public var animatableData: _ShapeSubtraction<T, U>.AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }

    public typealias Body = _ShapeView<_ShapeSubtraction<T, U>, ForegroundStyle>
}

// MARK: - AccessibilityZoomGestureAction

/// A ação de zoom que a acessibilidade entrega a `accessibilityZoomAction(_:)`.
@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
public struct AccessibilityZoomGestureAction {
    public enum Direction {
        case zoomIn
        case zoomOut

        public static func == (a: AccessibilityZoomGestureAction.Direction, b: AccessibilityZoomGestureAction.Direction) -> Bool {
            switch (a, b) {
            case (.zoomIn, .zoomIn), (.zoomOut, .zoomOut): return true
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(self == .zoomIn ? 0 : 1)
        }
    }

    public let direction: AccessibilityZoomGestureAction.Direction
    /// O ponto do gesto relativo ao quadro do elemento (0...1 nos dois eixos).
    public let location: UnitPoint
    /// O ponto do gesto nas coordenadas do elemento.
    public let point: CGPoint

    internal init(direction: AccessibilityZoomGestureAction.Direction, point: CGPoint, frame: CGRect) {
        self.direction = direction
        self.point = point
        let w = frame.width, h = frame.height
        self.location = UnitPoint(x: w == 0 ? 0.5 : (point.x - frame.minX) / w,
                                  y: h == 0 ? 0.5 : (point.y - frame.minY) / h)
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension AccessibilityZoomGestureAction.Direction: Equatable {}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension AccessibilityZoomGestureAction.Direction: Hashable {}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension AccessibilityZoomGestureAction.Direction: Sendable {}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension AccessibilityZoomGestureAction.Direction: BitwiseCopyable {}

// MARK: - LiftHoverEffect

/// O efeito de foco que "levanta" a view sob o ponteiro. Sem ponteiro de visionOS/iPadOS,
/// o mOS devolve o conteúdo como está.
@available(iOS 18.0, tvOS 18.0, visionOS 2.0, *)
@available(macOS, unavailable)
@available(watchOS, unavailable)
public struct LiftHoverEffect: CustomHoverEffect {
    public init() {}
    public func body(content: LiftHoverEffect.Content) -> some CustomHoverEffect {
        content
    }
}
