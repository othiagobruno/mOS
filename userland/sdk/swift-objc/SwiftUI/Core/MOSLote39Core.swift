// mOS — lote 39 do SwiftUI (Core): tipos públicos do SwiftUICore do SDK que o Core do mOS ainda não tinha, com os nomes
// e o leiaute do x86_64-apple-macos.swiftinterface do SwiftUICore.
//  - _ShapeLineSubtraction: as linhas da primeira forma fora da segunda (Shape.lineSubtraction). O Path do mOS ainda
//    não faz operações booleanas com contornos. A aproximação, a mesma do _ShapeLineIntersection: a primeira forma
//    inteira quando os retângulos não se cruzam ou só se cruzam em parte, e um caminho vazio quando a segunda cobre o
//    retângulo da primeira.
//  - _AligningSafeAreaRegionsIgnoringLayout2: o ignoresSafeArea(_:edges:alignment:). Expande a área proposta como o
//    _SafeAreaRegionsIgnoringLayout. Com alinhamento, o filho que não ocupa a área expandida fica nesse ponto dela;
//    sem alinhamento, fica no canto de cima à esquerda, como no modificador sem alinhamento.
public import Foundation
public import CoreGraphics

// MARK: - Subtração de linhas de formas

@available(macOS 14.0, *)
@frozen public struct _ShapeLineSubtraction<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline internal var lhs: T
    @usableFromInline internal var rhs: U
    @usableFromInline internal var eoFill: Bool

    @inlinable internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    nonisolated public func path(in r: CGRect) -> Path {
        let a = lhs.path(in: r)
        let b = rhs.path(in: r)
        if a.isEmpty || b.isEmpty { return a }
        if b.boundingRect.contains(a.boundingRect) { return Path() }
        return a
    }

    nonisolated public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        lhs.sizeThatFits(p)
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }

    public typealias Body = _ShapeView<_ShapeLineSubtraction<T, U>, ForegroundStyle>
}

// MARK: - Área segura com alinhamento

@available(macOS 26.0, *)
@frozen nonisolated public struct _AligningSafeAreaRegionsIgnoringLayout2 {
    @usableFromInline internal var regions: SafeAreaRegions
    @usableFromInline internal var edges: Edge.Set
    @usableFromInline internal var explicitAlignment: Alignment?

    @inlinable nonisolated package init(regions: SafeAreaRegions, edges: Edge.Set, alignment: Alignment?) {
        self.regions = regions
        self.edges = edges
        self.explicitAlignment = alignment
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}

@available(macOS 26.0, *)
extension _AligningSafeAreaRegionsIgnoringLayout2: UnaryLayout {
    package typealias PlacementContextType = _PositionAwarePlacementContext

    package func placement(of child: LayoutProxy, in context: _PositionAwarePlacementContext) -> _Placement {
        let insets = context.safeAreaInsets(matching: regions).in(edges)
        let size = context.proposedSize.inset(by: -insets)
        let origem = CGPoint.zero - insets.originOffset
        guard let alinhamento = explicitAlignment else {
            return _Placement(proposedSize: size, anchoring: .topLeading, at: origem)
        }
        // a área é o quadro do próprio layout expandido pelas margens ignoradas (a proposta pode ser maior que ele)
        let area = CGSize(width: context.size.width + insets.leading + insets.trailing,
                          height: context.size.height + insets.top + insets.bottom)
        let ponto = _mosPonto(alinhamento)
        return _Placement(proposedSize: size, anchoring: ponto,
                          at: CGPoint(x: origem.x + ponto.x * area.width, y: origem.y + ponto.y * area.height))
    }

    package func sizeThatFits(in proposedSize: _ProposedSize, context: SizeAndSpacingContext,
                              child: LayoutProxy) -> CGSize {
        child.size(in: proposedSize)
    }

    package func ignoresAutomaticPadding(child: LayoutProxy) -> Bool { true }

    /// O ponto da unidade que corresponde às guias padrão do alinhamento (as guias próprias ficam no centro).
    private func _mosPonto(_ a: Alignment) -> UnitPoint {
        let x: CGFloat = a.horizontal == .leading ? 0 : a.horizontal == .trailing ? 1 : 0.5
        let y: CGFloat = a.vertical == .top ? 0 : a.vertical == .bottom ? 1 : 0.5
        return UnitPoint(x: x, y: y)
    }
}

@available(macOS 26.0, *)
extension _AligningSafeAreaRegionsIgnoringLayout2: Sendable {}
