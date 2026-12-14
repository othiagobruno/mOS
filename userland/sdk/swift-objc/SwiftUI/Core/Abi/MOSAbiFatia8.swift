// mOS — ABI do SwiftUICore, fatia 8: nomes públicos do .swiftinterface do SwiftUICore (macOS 26) que o OpenSwiftUI
// não exporta. Assinaturas tiradas do swiftinterface; os corpos são do mOS.

public import Foundation

// MARK: - MeshGradient
//
// O init principal da Apple (`init(width:height:locations:colors:background:smoothsColors:colorSpace:)`) e a
// propriedade `colorSpace` levam `Gradient.ColorSpace`, que na Apple é struct pública e no OpenSwiftUI é enum
// `package`: o nome mangled não bate e eles ficam de fora. O resto do tipo (casos, pontos de Bézier, igualdade,
// propriedades, conformidades) segue o SDK.

@available(OpenSwiftUI_v6_0, *)
public struct MeshGradient: ShapeStyle, Equatable, Sendable {
    public enum Locations: Equatable, Sendable {
        case points([SIMD2<Float>])
        case bezierPoints([MeshGradient.BezierPoint])

        public static func == (a: MeshGradient.Locations, b: MeshGradient.Locations) -> Bool {
            switch (a, b) {
            case let (.points(x), .points(y)): return x == y
            case let (.bezierPoints(x), .bezierPoints(y)): return x == y
            default: return false
            }
        }

        /// Posições dos vértices (o ponto central de cada vértice Bézier).
        var mosPositions: [SIMD2<Float>] {
            switch self {
            case let .points(p): return p
            case let .bezierPoints(b): return b.map(\.position)
            }
        }
    }

    public enum Colors: Equatable, Sendable {
        case colors([Color])
        case resolvedColors([Color.Resolved])

        public static func == (a: MeshGradient.Colors, b: MeshGradient.Colors) -> Bool {
            switch (a, b) {
            case let (.colors(x), .colors(y)): return x == y
            case let (.resolvedColors(x), .resolvedColors(y)): return x == y
            default: return false
            }
        }

        var mosColors: [Color] {
            switch self {
            case let .colors(c): return c
            case let .resolvedColors(r): return r.map { Color($0) }
            }
        }
    }

    @frozen
    public struct BezierPoint: Equatable, Sendable {
        public var position: SIMD2<Float>
        public var leadingControlPoint: SIMD2<Float>
        public var topControlPoint: SIMD2<Float>
        public var trailingControlPoint: SIMD2<Float>
        public var bottomControlPoint: SIMD2<Float>

        @_alwaysEmitIntoClient
        public init(position: SIMD2<Float>, leadingControlPoint: SIMD2<Float>, topControlPoint: SIMD2<Float>,
                    trailingControlPoint: SIMD2<Float>, bottomControlPoint: SIMD2<Float>) {
            self.position = position
            self.leadingControlPoint = leadingControlPoint
            self.topControlPoint = topControlPoint
            self.trailingControlPoint = trailingControlPoint
            self.bottomControlPoint = bottomControlPoint
        }

        public static func == (a: MeshGradient.BezierPoint, b: MeshGradient.BezierPoint) -> Bool {
            a.position == b.position && a.leadingControlPoint == b.leadingControlPoint
                && a.topControlPoint == b.topControlPoint && a.trailingControlPoint == b.trailingControlPoint
                && a.bottomControlPoint == b.bottomControlPoint
        }
    }

    public var width: Int
    public var height: Int
    public var locations: MeshGradient.Locations
    public var colors: MeshGradient.Colors
    public var background: Color
    public var smoothsColors: Bool

    /// Init interno do mOS (o público da Apple leva `Gradient.ColorSpace`; veja o comentário do tipo).
    init(mosWidth width: Int, height: Int, locations: MeshGradient.Locations, colors: MeshGradient.Colors,
         background: Color, smoothsColors: Bool) {
        self.width = width
        self.height = height
        self.locations = locations
        self.colors = colors
        self.background = background
        self.smoothsColors = smoothsColors
    }

    public static func == (a: MeshGradient, b: MeshGradient) -> Bool {
        a.width == b.width && a.height == b.height && a.locations == b.locations && a.colors == b.colors
            && a.background == b.background && a.smoothsColors == b.smoothsColors
    }

    /// Aproximação da malha por um gradiente linear: o renderizador do mOS não desenha malhas. Cada linha da malha
    /// vira uma parada, com a cor do vértice que cai na diagonal (de cima à esquerda para baixo à direita) e a
    /// posição vertical média da linha. Sem cores, vale o fundo.
    var mosLinearApproximation: LinearGradient {
        let cs = colors.mosColors
        let pos = locations.mosPositions
        guard width > 0, height > 0, cs.count >= width * height else {
            return LinearGradient(colors: [background, background], startPoint: .top, endPoint: .bottom)
        }
        var stops: [Gradient.Stop] = []
        for r in 0 ..< height {
            let c = height > 1 ? (r * (width - 1)) / (height - 1) : 0
            var y: Float = height > 1 ? Float(r) / Float(height - 1) : 0
            if pos.count >= width * height {
                var s: Float = 0
                for k in 0 ..< width { s += pos[r * width + k].y }
                y = s / Float(width)
            }
            stops.append(Gradient.Stop(color: cs[r * width + c], location: CGFloat(min(max(y, 0), 1))))
        }
        if stops.count == 1 { stops.append(Gradient.Stop(color: stops[0].color, location: 1)) }
        return LinearGradient(stops: stops, startPoint: .topLeading, endPoint: .bottomTrailing)
    }

    public func _apply(to shape: inout _ShapeStyle_Shape) {
        mosLinearApproximation._apply(to: &shape)
    }

    public static func _apply(to type: inout _ShapeStyle_ShapeType) {
        LinearGradient._apply(to: &type)
    }

    public typealias Body = _ShapeView<Rectangle, MeshGradient>
    public typealias Resolved = Never
}

@available(OpenSwiftUI_v6_0, *)
extension MeshGradient: View {}

// MARK: - Animation: curva unitária e mola

@available(OpenSwiftUI_v5_0, *)
extension Animation {
    /// Animação de duração fixa que segue a curva unitária dada.
    public static func timingCurve(_ curve: UnitCurve, duration: TimeInterval) -> Animation {
        Animation(UnitCurveAnimation(curve: curve, duration: duration))
    }

    /// Mola interpolada a partir de um Spring (massa, rigidez e amortecimento dele).
    public static func interpolatingSpring(_ spring: Spring, initialVelocity: Double = 0.0) -> Animation {
        .interpolatingSpring(mass: spring.mass, stiffness: spring.stiffness, damping: spring.damping,
                             initialVelocity: initialVelocity)
    }
}

// MARK: - OnChangeValue

/// Par (valor antigo, valor novo) que o `onChange` entrega, com a marca de que houve mudança.
@available(OpenSwiftUI_v5_0, *)
package struct OnChangeValue<Value>: Equatable where Value: Equatable {
    @usableFromInline
    package let oldValue: Value
    @usableFromInline
    package let newValue: Value
    @usableFromInline
    package let changed: Bool

    @usableFromInline
    package init(oldValue: Value, newValue: Value, changed: Bool) {
        self.oldValue = oldValue
        self.newValue = newValue
        self.changed = changed
    }

    @usableFromInline
    package static func == (a: OnChangeValue<Value>, b: OnChangeValue<Value>) -> Bool {
        a.oldValue == b.oldValue && a.newValue == b.newValue && a.changed == b.changed
    }
}

@available(OpenSwiftUI_v5_0, *)
extension OnChangeValue: Sendable where Value: Sendable {}
