// ABI da fatia 1 (módulo do core): tipos da API pública do SwiftUICore que faltavam no mOS. Os nomes e as assinaturas
// seguem o SwiftUICore.swiftinterface do MacOSX.sdk; os corpos são do mOS.
public import Foundation

// MARK: - Interseção de linhas de formas

/// As linhas da primeira forma que ficam dentro da segunda. O Path do mOS ainda não faz operações booleanas com
/// contornos; a aproximação mantém as linhas da primeira forma quando os retângulos das duas se cruzam e devolve um
/// caminho vazio quando não se cruzam.
@available(macOS 14.0, *)
@frozen public struct _ShapeLineIntersection<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline internal var lhs: T
    @usableFromInline internal var rhs: U
    @usableFromInline internal var eoFill: Bool

    @inlinable internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    nonisolated public func path(in r: CGRect) -> Path {
        let a = lhs.path(in: r)
        let b = rhs.path(in: r)
        if a.isEmpty || b.isEmpty || !a.boundingRect.intersects(b.boundingRect) {
            return Path()
        }
        return a
    }

    nonisolated public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        let a = lhs.sizeThatFits(p)
        let b = rhs.sizeThatFits(p)
        return CGSize(width: min(a.width, b.width), height: min(a.height, b.height))
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }
}

// MARK: - Tipos de entrada de um gesto

/// De onde vêm os eventos que um gesto aceita: toque direto, toque indireto (trackpad), lápis ou ponteiro.
@available(macOS 26.0, *)
public struct GestureInputKinds: OptionSet, Sendable {
    public let rawValue: Int8
    public init(rawValue: Int8) { self.rawValue = rawValue }
    public static let directTouch = GestureInputKinds(rawValue: 1 << 0)
    public static let indirectTouch = GestureInputKinds(rawValue: 1 << 1)
    public static let pencil = GestureInputKinds(rawValue: 1 << 2)
    public static let pointer = GestureInputKinds(rawValue: 1 << 3)
    public static let all: GestureInputKinds = [.directTouch, .indirectTouch, .pencil, .pointer]
    public typealias RawValue = Int8
}

// MARK: - Fase do recentro do mundo

/// O começo e o fim de um recentro do espaço (visionOS). No Mac a fase nunca chega.
@available(macOS 26.0, *)
public enum WorldRecenterPhase: Sendable {
    case began
    case ended
    public static func == (a: WorldRecenterPhase, b: WorldRecenterPhase) -> Bool {
        switch (a, b) {
        case (.began, .began), (.ended, .ended): return true
        default: return false
        }
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(self == .began ? 0 : 1)
    }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

// MARK: - Dimensões em 3D

/// As dimensões de uma view em três eixos (visionOS): as do plano mais a profundidade.
@available(macOS, unavailable)
public struct ViewDimensions3D {
    let _plano: ViewDimensions
    let _profundidade: CGFloat

    public var width: CGFloat { _plano.width }
    public var height: CGFloat { _plano.height }
    public var depth: CGFloat { _profundidade }
    public subscript(guide: HorizontalAlignment) -> CGFloat { _plano[guide] }
    public subscript(guide: VerticalAlignment) -> CGFloat { _plano[guide] }
    public subscript(explicit guide: HorizontalAlignment) -> CGFloat? { _plano[explicit: guide] }
    public subscript(explicit guide: VerticalAlignment) -> CGFloat? { _plano[explicit: guide] }
}

@available(macOS, unavailable)
extension ViewDimensions3D: Equatable {
    public static func == (lhs: ViewDimensions3D, rhs: ViewDimensions3D) -> Bool {
        lhs.width == rhs.width && lhs.height == rhs.height && lhs.depth == rhs.depth
    }
}
