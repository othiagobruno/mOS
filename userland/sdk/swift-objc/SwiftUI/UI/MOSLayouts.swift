// mOS — pilhas e grades "lazy" e o Grid do SwiftUI.framework, com as assinaturas da Apple (o upstream OpenSwiftUI
// não as tem). No mOS o layout é o mesmo das pilhas comuns: a diferença da Apple é só criar as views sob demanda.
// As grades são Layouts próprios com a regra de colunas da Apple (fixed, flexible e adaptive).
public import Foundation
public import OpenSwiftUICore

// MARK: - PinnedScrollableViews

/// Tipos de view que ficam presos às bordas da área de rolagem.
@available(macOS 11.0, *)
public struct PinnedScrollableViews: OptionSet, Sendable {
    public let rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }
    public static let sectionHeaders = PinnedScrollableViews(rawValue: 1 << 0)
    public static let sectionFooters = PinnedScrollableViews(rawValue: 1 << 1)
}

// MARK: - LazyVStack / LazyHStack

@available(macOS 11.0, *)
public struct LazyVStack<Content>: View where Content: View {
    var alignment: HorizontalAlignment
    var spacing: CGFloat?
    var pinnedViews: PinnedScrollableViews
    var content: Content

    public init(alignment: HorizontalAlignment = .center, spacing: CGFloat? = nil,
                pinnedViews: PinnedScrollableViews = .init(), @ViewBuilder content: () -> Content) {
        self.alignment = alignment
        self.spacing = spacing
        self.pinnedViews = pinnedViews
        self.content = content()
    }

    public var body: some View {
        VStack(alignment: alignment, spacing: spacing) { content }
    }
}

@available(macOS 11.0, *)
public struct LazyHStack<Content>: View where Content: View {
    var alignment: VerticalAlignment
    var spacing: CGFloat?
    var pinnedViews: PinnedScrollableViews
    var content: Content

    public init(alignment: VerticalAlignment = .center, spacing: CGFloat? = nil,
                pinnedViews: PinnedScrollableViews = .init(), @ViewBuilder content: () -> Content) {
        self.alignment = alignment
        self.spacing = spacing
        self.pinnedViews = pinnedViews
        self.content = content()
    }

    public var body: some View {
        HStack(alignment: alignment, spacing: spacing) { content }
    }
}

// MARK: - GridItem

/// A descrição de uma linha ou coluna de uma grade lazy.
@available(macOS 11.0, *)
public struct GridItem: Sendable {
    public enum Size: Sendable {
        case fixed(CGFloat)
        case flexible(minimum: CGFloat = 10, maximum: CGFloat = .infinity)
        case adaptive(minimum: CGFloat, maximum: CGFloat = .infinity)
    }
    public var size: GridItem.Size
    public var spacing: CGFloat?
    public var alignment: Alignment?

    public init(_ size: GridItem.Size = .flexible(), spacing: CGFloat? = nil, alignment: Alignment? = nil) {
        self.size = size
        self.spacing = spacing
        self.alignment = alignment
    }
}

/// Espaço padrão entre células de grade (o mesmo das pilhas da Apple no macOS).
let _mosGridDefaultSpacing: CGFloat = 8

/// Tamanhos das trilhas (colunas de uma LazyVGrid, linhas de uma LazyHGrid) para um comprimento disponível.
/// Regra da Apple: fixed primeiro; adaptive cabe quantas trilhas de `minimum` couberem no espaço dela;
/// flexible divide o resto em partes iguais, presas entre minimum e maximum.
func _mosGridTracks(_ items: [GridItem], length: CGFloat?) -> [(size: CGFloat, spacing: CGFloat, alignment: Alignment?)] {
    var expanded: [(size: CGFloat?, min: CGFloat, max: CGFloat, spacing: CGFloat, alignment: Alignment?, adaptive: Bool)] = []
    for item in items {
        let sp = item.spacing ?? _mosGridDefaultSpacing
        switch item.size {
        case .fixed(let w): expanded.append((w, w, w, sp, item.alignment, false))
        case .flexible(let mn, let mx): expanded.append((nil, mn, mx, sp, item.alignment, false))
        case .adaptive(let mn, let mx): expanded.append((nil, mn, mx, sp, item.alignment, true))
        }
    }
    guard !expanded.isEmpty else { return [] }
    let total = length ?? expanded.reduce(0) { $0 + ($1.size ?? $1.min) } + expanded.dropLast().reduce(0) { $0 + $1.spacing }
    let fixed = expanded.compactMap(\.size).reduce(0, +)
    let gaps = expanded.dropLast().reduce(0) { $0 + $1.spacing }
    let flexCount = CGFloat(expanded.filter { $0.size == nil }.count)
    let share = flexCount > 0 ? max(0, (total - fixed - gaps) / flexCount) : 0
    var out: [(CGFloat, CGFloat, Alignment?)] = []
    for e in expanded {
        if let s = e.size {
            out.append((s, e.spacing, e.alignment))
        } else if e.adaptive {
            // quantas trilhas de `min` cabem na parte desta, cada uma com o espaçamento dela
            let n = max(1, Int((share + e.spacing) / (e.min + e.spacing)))
            let each = min(e.max, (share - CGFloat(n - 1) * e.spacing) / CGFloat(n))
            for _ in 0..<n { out.append((max(each, 0), e.spacing, e.alignment)) }
        } else {
            out.append((min(max(share, e.min), e.max), e.spacing, e.alignment))
        }
    }
    return out.map { (size: $0.0, spacing: $0.1, alignment: $0.2) }
}

/// Grade com trilhas no eixo cruzado (`vertical`: colunas, cresce para baixo; senão linhas, cresce para a direita).
struct _MOSLazyGridLayout: Layout {
    var items: [GridItem]
    var vertical: Bool
    var alignment: Alignment
    var spacing: CGFloat?

    private func arrange(_ proposal: ProposedViewSize, _ subviews: Subviews)
        -> (tracks: [(size: CGFloat, spacing: CGFloat, alignment: Alignment?)], lines: [CGFloat], size: CGSize) {
        let tracks = _mosGridTracks(items, length: vertical ? proposal.width : proposal.height)
        guard !tracks.isEmpty else { return ([], [], .zero) }
        let lineSpacing = spacing ?? _mosGridDefaultSpacing
        var lines: [CGFloat] = []
        var i = 0
        while i < subviews.count {
            var line: CGFloat = 0
            for t in tracks where i < subviews.count {
                let s = subviews[i].sizeThatFits(vertical ? ProposedViewSize(width: t.size, height: nil)
                                                          : ProposedViewSize(width: nil, height: t.size))
                line = max(line, vertical ? s.height : s.width)
                i += 1
            }
            lines.append(line)
        }
        let cross = tracks.reduce(0) { $0 + $1.size } + tracks.dropLast().reduce(0) { $0 + $1.spacing }
        let main = lines.reduce(0, +) + CGFloat(max(lines.count - 1, 0)) * lineSpacing
        return (tracks, lines, vertical ? CGSize(width: cross, height: main) : CGSize(width: main, height: cross))
    }

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        arrange(proposal, subviews).size
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let (tracks, lines, size) = arrange(proposal, subviews)
        guard !tracks.isEmpty else { return }
        let lineSpacing = spacing ?? _mosGridDefaultSpacing
        // o bloco de trilhas é alinhado no eixo cruzado conforme `alignment`
        let crossFree = vertical ? bounds.width - size.width : bounds.height - size.height
        let crossStart: CGFloat
        if vertical {
            switch alignment.horizontal { case .leading: crossStart = 0; case .trailing: crossStart = crossFree; default: crossStart = crossFree / 2 }
        } else {
            switch alignment.vertical { case .top: crossStart = 0; case .bottom: crossStart = crossFree; default: crossStart = crossFree / 2 }
        }
        var i = 0
        var mainPos: CGFloat = 0
        for line in lines {
            var crossPos = crossStart
            for t in tracks where i < subviews.count {
                let cellAlign = t.alignment ?? .center
                let p = vertical ? ProposedViewSize(width: t.size, height: line) : ProposedViewSize(width: line, height: t.size)
                let s = subviews[i].sizeThatFits(p)
                let cw = vertical ? t.size : line, ch = vertical ? line : t.size
                let ox: CGFloat, oy: CGFloat
                switch cellAlign.horizontal { case .leading: ox = 0; case .trailing: ox = cw - s.width; default: ox = (cw - s.width) / 2 }
                switch cellAlign.vertical { case .top: oy = 0; case .bottom: oy = ch - s.height; default: oy = (ch - s.height) / 2 }
                let x = bounds.minX + (vertical ? crossPos : mainPos) + ox
                let y = bounds.minY + (vertical ? mainPos : crossPos) + oy
                subviews[i].place(at: CGPoint(x: x, y: y), anchor: .topLeading, proposal: p)
                crossPos += t.size + t.spacing
                i += 1
            }
            mainPos += line + lineSpacing
        }
    }
}

@available(macOS 11.0, *)
public struct LazyVGrid<Content>: View where Content: View {
    var columns: [GridItem]
    var alignment: HorizontalAlignment
    var spacing: CGFloat?
    var pinnedViews: PinnedScrollableViews
    var content: Content

    public init(columns: [GridItem], alignment: HorizontalAlignment = .center, spacing: CGFloat? = nil,
                pinnedViews: PinnedScrollableViews = .init(), @ViewBuilder content: () -> Content) {
        self.columns = columns
        self.alignment = alignment
        self.spacing = spacing
        self.pinnedViews = pinnedViews
        self.content = content()
    }

    public var body: some View {
        _MOSLazyGridLayout(items: columns, vertical: true, alignment: Alignment(horizontal: alignment, vertical: .top),
                           spacing: spacing) { content }
    }
}

@available(macOS 11.0, *)
public struct LazyHGrid<Content>: View where Content: View {
    var rows: [GridItem]
    var alignment: VerticalAlignment
    var spacing: CGFloat?
    var pinnedViews: PinnedScrollableViews
    var content: Content

    public init(rows: [GridItem], alignment: VerticalAlignment = .center, spacing: CGFloat? = nil,
                pinnedViews: PinnedScrollableViews = .init(), @ViewBuilder content: () -> Content) {
        self.rows = rows
        self.alignment = alignment
        self.spacing = spacing
        self.pinnedViews = pinnedViews
        self.content = content()
    }

    public var body: some View {
        _MOSLazyGridLayout(items: rows, vertical: false, alignment: Alignment(horizontal: .leading, vertical: alignment),
                           spacing: spacing) { content }
    }
}

// MARK: - Grid / GridRow (macOS 13)

/// Marca as células de um mesmo GridRow (o objeto muda de uma linha para outra).
final class _MOSGridRowMark {}

struct _MOSGridRowKey: LayoutValueKey {
    static var defaultValue: _MOSGridRowMark? { nil }
}

struct _MOSGridColumnsKey: LayoutValueKey {
    static var defaultValue: Int { 1 }
}

struct _MOSGridRowRoot: _VariadicView_MultiViewRoot {
    let mark: _MOSGridRowMark
    func body(children: _VariadicView.Children) -> some View {
        ForEach(children) { child in child.layoutValue(key: _MOSGridRowKey.self, value: mark) }
    }
}

/// Uma linha de um Grid.
@available(macOS 13.0, *)
@frozen
public struct GridRow<Content>: View where Content: View {
    @usableFromInline internal var alignment: VerticalAlignment?
    @usableFromInline internal var content: Content

    @inlinable public init(alignment: VerticalAlignment? = nil, @ViewBuilder content: () -> Content) {
        self.alignment = alignment
        self.content = content()
    }

    public var body: some View {
        _VariadicView.Tree(_MOSGridRowRoot(mark: _MOSGridRowMark())) { content }
    }
}

struct _MOSGridColumnAlignmentKey: LayoutValueKey {
    static var defaultValue: AlignmentKey? { nil }
}

struct _MOSGridAnchorKey: LayoutValueKey {
    static var defaultValue: UnitPoint? { nil }
}

struct _MOSGridUnsizedKey: LayoutValueKey {
    static var defaultValue: Axis.Set { [] }
}

// Os modificadores de célula têm o nome e os campos dos da Apple (os apps que embutem gridCellColumns e cia.
// constroem estes tipos e os passam a modifier(_:)). Os primitivos repassam o grafo a um modificador com corpo.

/// Quantas células a célula ocupa no eixo (o Grid do mOS só usa o horizontal: colunas).
@available(macOS 13.0, *)
@frozen
public struct _GridCellSizeModifier: ViewModifier, PrimitiveViewModifier {
    @usableFromInline internal var count: Int
    @usableFromInline internal var axis: Axis
    @inlinable internal init(count: Int, axis: Axis) {
        self.count = count
        self.axis = axis
    }
    var _mosAux: _MOSGridValor<_MOSGridColumnsKey> {
        _MOSGridValor(valor: axis == .horizontal ? Swift.max(1, count) : 1)
    }
    public static func _makeView(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSGridValor<_MOSGridColumnsKey>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public static func _makeViewList(modifier: _GraphValue<Self>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _MOSGridValor<_MOSGridColumnsKey>._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public typealias Body = Never
}

/// O alinhamento horizontal da coluna da célula (a chave do guia, como na Apple).
@available(macOS 13.0, *)
@frozen
public struct _GridAlignmentModifier: ViewModifier, PrimitiveViewModifier {
    @usableFromInline internal var alignment: AlignmentKey
    @inlinable internal init(alignment: AlignmentKey) { self.alignment = alignment }
    var _mosAux: _MOSGridValor<_MOSGridColumnAlignmentKey> { _MOSGridValor(valor: alignment) }
    public static func _makeView(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSGridValor<_MOSGridColumnAlignmentKey>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public static func _makeViewList(modifier: _GraphValue<Self>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _MOSGridValor<_MOSGridColumnAlignmentKey>._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public typealias Body = Never
}

/// Grava um valor de layout da célula: o corpo dos modificadores primitivos do Grid.
struct _MOSGridValor<K: LayoutValueKey>: ViewModifier {
    var valor: K.Value
    func body(content: Content) -> some View {
        content.layoutValue(key: K.self, value: valor)
    }
}

/// O ponto da célula que se alinha ao ponto correspondente do espaço dela.
@available(macOS 13.0, *)
@frozen
public struct _GridAnchorModifier: ViewModifier, PrimitiveViewModifier {
    @usableFromInline internal var anchor: UnitPoint
    @inlinable internal init(anchor: UnitPoint) { self.anchor = anchor }
    var _mosAux: _MOSGridValor<_MOSGridAnchorKey> { _MOSGridValor(valor: anchor) }
    public static func _makeView(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSGridValor<_MOSGridAnchorKey>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public static func _makeViewList(modifier: _GraphValue<Self>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _MOSGridValor<_MOSGridAnchorKey>._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public typealias Body = Never
}

/// Os eixos em que a célula não conta para o tamanho da linha/coluna (ela ocupa o espaço que sobrar).
@available(macOS 13.0, *)
@frozen
public struct _GridUnsizedAxesModifier: ViewModifier, PrimitiveViewModifier {
    @usableFromInline internal var axes: Axis.Set
    @inlinable internal init(axes: Axis.Set) { self.axes = axes }
    var _mosAux: _MOSGridValor<_MOSGridUnsizedKey> { _MOSGridValor(valor: axes) }
    public static func _makeView(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSGridValor<_MOSGridUnsizedKey>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public static func _makeViewList(modifier: _GraphValue<Self>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _MOSGridValor<_MOSGridUnsizedKey>._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }
    public typealias Body = Never
}

@available(macOS 13.0, *)
extension View {
    /// Quantas colunas esta célula ocupa num Grid.
    public func gridCellColumns(_ count: Int) -> some View {
        modifier(_GridCellSizeModifier(count: count, axis: .horizontal))
    }

    /// O alinhamento horizontal da coluna desta célula.
    public func gridColumnAlignment(_ guide: HorizontalAlignment) -> some View {
        modifier(_GridAlignmentModifier(alignment: guide.key))
    }

    /// O ponto de âncora desta célula no espaço dela.
    public func gridCellAnchor(_ anchor: UnitPoint) -> some View {
        modifier(_GridAnchorModifier(anchor: anchor))
    }

    /// Os eixos em que esta célula não pede espaço.
    public func gridCellUnsizedAxes(_ axes: Axis.Set) -> some View {
        modifier(_GridUnsizedAxesModifier(axes: axes))
    }
}

/// O layout do Grid, com os campos da Apple: colunas com a largura da maior célula, linhas com a altura da maior
/// célula; uma view fora de GridRow ocupa a linha inteira.
@available(macOS 13.0, *)
@frozen
public struct GridLayout {
    public var alignment: Alignment
    public var horizontalSpacing: CGFloat?
    public var verticalSpacing: CGFloat?

    @inlinable
    public init(alignment: Alignment = .center, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil) {
        self.alignment = alignment
        self.horizontalSpacing = horizontalSpacing
        self.verticalSpacing = verticalSpacing
    }
}

@available(macOS 13.0, *)
extension GridLayout {
    /// O cache do layout (vazio: o Grid do mOS mede a cada passada).
    public struct Cache {}
}

/// O GridLayout é a raiz variádica do Grid, como na Apple: o grafo vai para a raiz de layout genérica.
@available(macOS 13.0, *)
extension GridLayout: _VariadicView.UnaryViewRoot {
    var _mosRaiz: _LayoutRoot<GridLayout> { _LayoutRoot(self) }
    public static func _makeView(root: _GraphValue<GridLayout>, inputs: _ViewInputs,
                                 body: (_Graph, _ViewInputs) -> _ViewListOutputs) -> _ViewOutputs {
        _LayoutRoot<GridLayout>._makeView(root: root[\._mosRaiz], inputs: inputs, body: body)
    }
    public typealias Body = Never
}

@available(macOS 13.0, *)
extension GridLayout: Layout {
    private var hSpacing: CGFloat { horizontalSpacing ?? _mosGridDefaultSpacing }
    private var vSpacing: CGFloat { verticalSpacing ?? _mosGridDefaultSpacing }

    /// linhas de índices de subview; uma view fora de GridRow ocupa a linha inteira
    private func rows(_ subviews: Subviews) -> [[Int]] {
        var out: [[Int]] = []
        var last: _MOSGridRowMark?
        for i in subviews.indices {
            let m = subviews[i][_MOSGridRowKey.self]
            if let m, m === last, !out.isEmpty { out[out.count - 1].append(i) } else { out.append([i]) }
            last = m
        }
        return out
    }

    private func measure(_ subviews: Subviews) -> (rows: [[Int]], cols: [CGFloat], heights: [CGFloat],
                                                   colAlign: [Int: AlignmentKey]) {
        let rs = rows(subviews)
        var cols: [CGFloat] = []
        var heights: [CGFloat] = []
        var colAlign: [Int: AlignmentKey] = [:]
        for r in rs {
            var c = 0
            var h: CGFloat = 0
            let full = r.count == 1 && subviews[r[0]][_MOSGridRowKey.self] == nil
            for i in r {
                let unsized = subviews[i][_MOSGridUnsizedKey.self]
                let s = subviews[i].sizeThatFits(.unspecified)
                let span = full ? 0 : subviews[i][_MOSGridColumnsKey.self]
                if span == 1 {
                    while cols.count <= c { cols.append(0) }
                    if !unsized.contains(.horizontal) { cols[c] = Swift.max(cols[c], s.width) }
                    if let a = subviews[i][_MOSGridColumnAlignmentKey.self] { colAlign[c] = a }
                }
                c += Swift.max(span, 1)
                if !unsized.contains(.vertical) { h = Swift.max(h, s.height) }
            }
            heights.append(h)
        }
        return (rs, cols, heights, colAlign)
    }

    public func makeCache(subviews: Subviews) -> Cache { Cache() }
    public func updateCache(_ cache: inout Cache, subviews: Subviews) {}
    public func spacing(subviews: Subviews, cache: inout Cache) -> ViewSpacing { ViewSpacing() }
    public func explicitAlignment(of guide: HorizontalAlignment, in bounds: CGRect, proposal: ProposedViewSize,
                                  subviews: Subviews, cache: inout Cache) -> CGFloat? { nil }
    public func explicitAlignment(of guide: VerticalAlignment, in bounds: CGRect, proposal: ProposedViewSize,
                                  subviews: Subviews, cache: inout Cache) -> CGFloat? { nil }

    public func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout Cache) -> CGSize {
        let (_, cols, heights, _) = measure(subviews)
        let w = cols.reduce(0, +) + CGFloat(Swift.max(cols.count - 1, 0)) * hSpacing
        let h = heights.reduce(0, +) + CGFloat(Swift.max(heights.count - 1, 0)) * vSpacing
        return CGSize(width: w, height: h)
    }

    public func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout Cache) {
        let (rs, cols, heights, colAlign) = measure(subviews)
        let width = cols.reduce(0, +) + CGFloat(Swift.max(cols.count - 1, 0)) * hSpacing
        var y = bounds.minY
        for (ri, r) in rs.enumerated() {
            let full = r.count == 1 && subviews[r[0]][_MOSGridRowKey.self] == nil
            var c = 0
            var x = bounds.minX
            for i in r {
                let span = full ? cols.count : Swift.max(subviews[i][_MOSGridColumnsKey.self], 1)
                let end = Swift.min(c + span, cols.count)
                let cw = c < end ? cols[c..<end].reduce(0, +) + CGFloat(end - c - 1) * hSpacing : (full ? width : 0)
                let ch = heights[ri]
                let s = subviews[i].sizeThatFits(ProposedViewSize(width: cw, height: ch))
                let ux: CGFloat, uy: CGFloat
                if let a = subviews[i][_MOSGridAnchorKey.self] {
                    ux = a.x; uy = a.y
                } else {
                    let h = (span == 1 ? colAlign[c] : nil) ?? alignment.horizontal.key
                    ux = h == HorizontalAlignment.leading.key ? 0 : (h == HorizontalAlignment.trailing.key ? 1 : 0.5)
                    switch alignment.vertical { case .top: uy = 0; case .bottom: uy = 1; default: uy = 0.5 }
                }
                subviews[i].place(at: CGPoint(x: x + (cw - s.width) * ux, y: y + (ch - s.height) * uy),
                                  anchor: .topLeading, proposal: ProposedViewSize(width: cw, height: ch))
                x += cw + hSpacing
                c = end
            }
            y += heights[ri] + vSpacing
        }
    }
}

/// Um contêiner que arruma as views numa grade bidimensional. O armazenamento é o da Apple (`_tree` com a raiz
/// `GridLayout`): um app que embute o init da Apple monta o mesmo valor que este init.
@available(macOS 13.0, *)
@frozen
public struct Grid<Content>: View where Content: View {
    @usableFromInline
    var _tree: _VariadicView.Tree<GridLayout, Content>

    public init(alignment: Alignment = .center, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil,
                @ViewBuilder content: () -> Content) {
        _tree = _VariadicView.Tree(GridLayout(alignment: alignment, horizontalSpacing: horizontalSpacing,
                                              verticalSpacing: verticalSpacing), content: content)
    }

    public var body: some View { _tree }
}
