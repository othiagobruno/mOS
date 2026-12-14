// mOS — contêineres do SwiftUI que o OpenSwiftUI não declara e que os binários da Apple importam.
// As assinaturas públicas já existentes (ScrollView, TextEditor, List, TabView, tabItem, popover) ficam.
// O que muda é o corpo: rolagem com recorte, abas, popover na árvore e glassEffect com vidro chapado.
// O vidro não amostra o fundo (mos_sui_glass_fallback: fallback=1, samples_backdrop=0).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import CoreGraphics   // CGFloat/CGRect na API pública (InternalImportsByDefault)
import Combine
import Foundation
import MOSBridge

// MARK: - Rolagem

/// O offset é @Published: a roda do mouse e o ScrollViewProxy.scrollTo mudam fora de uma ação de view, e o corpo
/// que desenha (MOSScrollBody, @ObservedObject) só é refeito se o grafo souber da mudança.
final class MOSScrollSlot: ObservableObject {
    var frame = CGRect.zero
    var viewport = CGSize.zero
    var content = CGSize.zero
    @Published var offset = CGPoint.zero
    /// o offset com que o conteúdo foi posto no último render (os quadros anotados para o scrollTo são desse render)
    var measuredOffset = CGPoint.zero
    /// a âncora de defaultScrollAnchor já foi aplicada
    var anchorApplied = false
    var vertical = true
    var horizontal = false
    var showsIndicators = true
}

private final class MOSScrollLink {
    weak var slot: MOSScrollSlot?
    init(_ slot: MOSScrollSlot) { self.slot = slot }
}

enum MOSScrollHub {
    nonisolated(unsafe) fileprivate static var links: [MOSScrollLink] = []
    nonisolated(unsafe) private static var installed = false

    static func register(_ slot: MOSScrollSlot) {
        let id = ObjectIdentifier(slot)
        links.removeAll { $0.slot == nil || ($0.slot.map { ObjectIdentifier($0) == id } ?? false) }
        links.append(MOSScrollLink(slot))
        guard !installed else { return }
        installed = true
        MOSScrollInput.handlers.append { event in
            links.removeAll { $0.slot == nil }
            let alive = links.compactMap(\.slot)
            let hits = alive.filter { mosScrollContains($0.frame, event.location) }
            let target = hits.min { mosScrollArea($0.frame) < mosScrollArea($1.frame) }
                ?? (alive.count == 1 ? alive[0] : nil)
            guard let slot = target else { return false }
            var next = slot.offset
            if slot.vertical {
                next.y = mosScrollClamp(slot.offset.y, -event.delta.height, slot.viewport.height, slot.content.height)
            }
            if slot.horizontal {
                next.x = mosScrollClamp(slot.offset.x, -event.delta.width, slot.viewport.width, slot.content.width)
            }
            if next == slot.offset { return true }
            slot.offset = next
            _MOSHostingState.renderAll()
            return true
        }
    }
}

extension MOSScrollHub {
    /// Rola o menor ScrollView que contém `item` (quadro global medido no último render) para mostrá-lo: com
    /// `anchor`, o ponto do item vai ao mesmo ponto do viewport; sem, rola o mínimo para o item ficar visível.
    /// `candidates` restringe a busca (os ScrollView de dentro de um ScrollViewReader); `nil` procura em todos os vivos.
    @discardableResult
    static func scroll(toGlobal item: CGRect, anchor: UnitPoint?, in candidates: [MOSScrollSlot]? = nil) -> Bool {
        links.removeAll { $0.slot == nil }
        let pool = candidates ?? links.compactMap(\.slot)
        let hits = pool.filter { slot in
            let x = item.minX - slot.frame.minX + slot.measuredOffset.x
            let y = item.minY - slot.frame.minY + slot.measuredOffset.y
            return x >= -0.5 && y >= -0.5 && x < max(slot.content.width, slot.viewport.width) + 0.5
                && y < max(slot.content.height, slot.viewport.height) + 0.5
        }
        guard let slot = hits.min(by: { mosScrollArea($0.frame) < mosScrollArea($1.frame) })
            ?? (pool.count == 1 ? pool[0] : nil) else { return false }
        var next = slot.offset
        let ix = item.minX - slot.frame.minX + slot.measuredOffset.x
        let iy = item.minY - slot.frame.minY + slot.measuredOffset.y
        if slot.vertical {
            next.y = mosScrollTarget(iy, item.height, slot.viewport.height, slot.content.height, slot.offset.y, anchor?.y)
        }
        if slot.horizontal {
            next.x = mosScrollTarget(ix, item.width, slot.viewport.width, slot.content.width, slot.offset.x, anchor?.x)
        }
        if next != slot.offset {
            slot.offset = next
            _MOSHostingState.renderAll()
        }
        return true
    }
}

/// O offset novo num eixo (a mesma conta da Apple): com âncora, alinha `anchor` do alvo a `anchor` do viewport;
/// sem âncora, o mínimo para o alvo caber. Sempre dentro de [0, conteúdo - viewport].
func mosScrollTarget(_ pos: CGFloat, _ size: CGFloat, _ viewport: CGFloat, _ content: CGFloat,
                     _ current: CGFloat, _ anchor: CGFloat?) -> CGFloat {
    let maxOffset = max(content - viewport, 0)
    var value: CGFloat
    if let a = anchor {
        value = pos + a * size - a * viewport
    } else if pos < current {
        value = pos
    } else if pos + size > current + viewport {
        value = min(pos, pos + size - viewport)
    } else {
        value = current
    }
    return min(max(value, 0), maxOffset)
}

private func mosScrollContains(_ r: CGRect, _ p: CGPoint) -> Bool {
    r.width > 0 && r.height > 0 && p.x >= r.minX && p.x < r.maxX && p.y >= r.minY && p.y < r.maxY
}

private func mosScrollArea(_ r: CGRect) -> CGFloat { max(r.width, 0) * max(r.height, 0) }

private func mosScrollClamp(_ offset: CGFloat, _ delta: CGFloat, _ viewport: CGFloat, _ content: CGFloat) -> CGFloat {
    CGFloat(mos_sui_clamp_offset(Double(offset), Double(delta), Double(viewport), Double(content)))
}

/// Lê o tamanho ideal do conteúdo (o background recebe o tamanho da view com fixedSize).
private struct MOSScrollMeasure: View {
    var slot: MOSScrollSlot
    var viewport: CGSize
    var frame: CGRect
    var vertical: Bool
    var horizontal: Bool
    var showsIndicators: Bool
    var targets: _MOSScrollTargets?
    var anchor: UnitPoint?

    var body: some View {
        GeometryReader { inner in
            MOSScrollNote(slot: slot, content: inner.size, viewport: viewport, frame: frame,
                          vertical: vertical, horizontal: horizontal, showsIndicators: showsIndicators,
                          targets: targets, anchor: anchor)
        }
    }
}

private struct MOSScrollNote: View {
    init(slot: MOSScrollSlot, content: CGSize, viewport: CGSize, frame: CGRect, vertical: Bool, horizontal: Bool, showsIndicators: Bool,
         targets: _MOSScrollTargets?, anchor: UnitPoint?) {
        slot.measuredOffset = slot.offset
        slot.content = content
        slot.viewport = viewport
        slot.frame = frame
        slot.vertical = vertical
        slot.horizontal = horizontal
        slot.showsIndicators = showsIndicators
        MOSScrollHub.register(slot)
        targets?.addSlot(slot)
        // defaultScrollAnchor: na primeira medida com conteúdo, o offset vai para a âncora (ex.: .bottom = fim)
        if let anchor, !slot.anchorApplied, content.width > 0 || content.height > 0 {
            slot.anchorApplied = true
            let maxY = max(content.height - viewport.height, 0), maxX = max(content.width - viewport.width, 0)
            if vertical { slot.offset.y = maxY * anchor.y }
            if horizontal { slot.offset.x = maxX * anchor.x }
        }
    }

    var body: some View { Color.clear }
}

/// Polegar parado no viewport (não acompanha o offset do conteúdo). A conta é a mesma do teste C.
private func mosScrollThumbRect(_ slot: MOSScrollSlot, _ viewport: CGSize, _ vertical: Bool) -> CGRect? {
    let span = vertical ? viewport.height : viewport.width
    let content = vertical ? slot.content.height : slot.content.width
    let offset = vertical ? slot.offset.y : slot.offset.x
    var x = 0.0, y = 0.0, w = 0.0, h = 0.0
    let on = mos_sui_indicator(
        Double(offset), Double(span), Double(content), Int32(slot.showsIndicators ? 1 : 0),
        0, 0, Double(viewport.width), Double(viewport.height), Int32(vertical ? 1 : 0),
        &x, &y, &w, &h)
    if on == 0 || w < 1 || h < 1 { return nil }
    return CGRect(x: x, y: y, width: w, height: h)
}

private struct MOSScrollThumbBar: View {
    var slot: MOSScrollSlot
    var viewport: CGSize
    var vertical: Bool

    var body: some View {
        let rect = mosScrollThumbRect(slot, viewport, vertical)
        if let rect {
            RoundedRectangle(cornerRadius: 2.5)
                .fill(Color.gray.opacity(0.9))
                .frame(width: rect.width, height: rect.height)
                .offset(x: rect.minX, y: rect.minY)
        }
    }
}

private struct MOSScrollThumb: View {
    var slot: MOSScrollSlot
    var viewport: CGSize

    var body: some View {
        ZStack(alignment: .topLeading) {
            if slot.vertical { MOSScrollThumbBar(slot: slot, viewport: viewport, vertical: true) }
            if slot.horizontal { MOSScrollThumbBar(slot: slot, viewport: viewport, vertical: false) }
        }
    }
}

@available(macOS 10.15, *)
public struct ScrollView<Content>: View where Content: View {
    public var content: Content
    public var axes: Axis.Set
    public var showsIndicators: Bool
    @State private var slot = MOSScrollSlot()

    public init(_ axes: Axis.Set = .vertical, showsIndicators: Bool = true, @ViewBuilder content: () -> Content) {
        self.axes = axes
        self.showsIndicators = showsIndicators
        self.content = content()
    }

    public var body: some View {
        MOSScrollBody(slot: slot, content: content, axes: axes, showsIndicators: showsIndicators)
    }
}

private struct MOSScrollBody<Content: View>: View {
    @ObservedObject var slot: MOSScrollSlot
    var content: Content
    var axes: Axis.Set
    var showsIndicators: Bool
    @Environment(\._mosScrollTargets) private var scrollTargets
    @Environment(\._mosScrollIndicators) private var scrollIndicators
    @Environment(\._mosScrollContentMargins) private var contentMargins
    @Environment(\._mosDefaultScrollAnchor) private var defaultAnchor

    var body: some View {
        let vertical = axes.contains(.vertical)
        let horizontal = axes.contains(.horizontal)
        let shows = showsIndicators
            && (!vertical || scrollIndicators.vertical.shows) && (!horizontal || scrollIndicators.horizontal.shows)
        let offset = slot.offset
        return GeometryReader { proxy in
            ZStack(alignment: .topLeading) {
                content
                    .environment(\._mosContainerSize, CGSize(
                        width: max(0, proxy.size.width - contentMargins.leading - contentMargins.trailing),
                        height: max(0, proxy.size.height - contentMargins.top - contentMargins.bottom)))
                    .padding(contentMargins)
                    .fixedSize(horizontal: horizontal, vertical: vertical)
                    // no eixo que não rola o conteúdo ocupa ao menos o viewport e fica centralizado, como na Apple
                    .frame(minWidth: vertical && !horizontal ? proxy.size.width : nil,
                           minHeight: horizontal && !vertical ? proxy.size.height : nil,
                           alignment: vertical && !horizontal ? .top : (horizontal && !vertical ? .leading : .topLeading))
                    .background(
                        MOSScrollMeasure(slot: slot, viewport: proxy.size, frame: proxy.frame(in: .global),
                                         vertical: vertical, horizontal: horizontal, showsIndicators: shows,
                                         targets: scrollTargets, anchor: defaultAnchor)
                    )
                    .offset(x: horizontal ? -offset.x : 0, y: vertical ? -offset.y : 0)
                MOSScrollThumb(slot: slot, viewport: proxy.size)
            }
        }
        .clipped()
    }
}

// MARK: - TextEditor
// O corpo (caret, seleção, digitação) está em MOSTextEditor.swift.

// MARK: - List

@available(macOS 10.15, *)
public struct List<SelectionValue, Content>: View where SelectionValue: Hashable, Content: View {
    var content: Content
    /// seleção de várias linhas (Set) ou de uma (valor): cada linha é selecionada pela tag ou pelo id do ForEach.
    /// As Bindings ficam não opcionais: só assim entram como DynamicProperty e a List vê a troca da seleção feita por
    /// ela mesma (o clique) mesmo quando ninguém acima lê o valor; `modo` diz qual vale (0 nenhuma, 1 Set, 2 valor).
    var multipleB: Binding<Set<SelectionValue>> = .constant([])
    var singleB: Binding<SelectionValue?> = .constant(nil)
    var modo = 0
    @Environment(\._mosListStyle) private var style

    public var body: some View {
        ScrollView {
            if modo == 0 {
                VStack(alignment: .leading, spacing: 0) { content }
                    .padding(style.inset ? 8 : 0)
            } else {
                _VariadicView.Tree(_MOSListSelectionRoot(multiple: modo == 1 ? multipleB : nil, single: modo == 2 ? singleB : nil,
                                                         atual: modo == 1 ? multipleB.wrappedValue : Set(singleB.wrappedValue.map { [$0] } ?? []),
                                                         style: style)) { content }
                    .padding(style.inset ? 8 : 0)
            }
        }
        .background(style.sidebar ? Color.gray.opacity(0.08) : Color.clear)
    }
}

@available(macOS 10.15, *)
extension List {
    public init(selection: Binding<Set<SelectionValue>>?, @ViewBuilder content: () -> Content) {
        self.content = content()
        if let selection { multipleB = selection; modo = 1 }
    }

    @available(macOS 13.0, *)
    public init(selection: Binding<SelectionValue>, @ViewBuilder content: () -> Content) {
        self.content = content()
        singleB = Binding(get: { selection.wrappedValue }, set: { if let v = $0 { selection.wrappedValue = v } })
        modo = 2
    }

    public init(selection: Binding<SelectionValue?>?, @ViewBuilder content: () -> Content) {
        self.content = content()
        if let selection { singleB = selection; modo = 2 }
    }
}

/// Linhas selecionáveis: o toque seleciona (⌘ alterna na seleção múltipla) e a linha selecionada ganha o realce.
/// `atual` é o valor da seleção no corpo da List: a raiz muda junto com ele e o realce acompanha.
struct _MOSListSelectionRoot<SelectionValue: Hashable>: _VariadicView_MultiViewRoot {
    var multiple: Binding<Set<SelectionValue>>?
    var single: Binding<SelectionValue?>?
    var atual: Set<SelectionValue>
    var style: _MOSListStyleInfo

    func body(children: _VariadicView.Children) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            ForEach(Array(children.enumerated()), id: \.offset) { i, child in
                let tag = child.traits.tag(for: SelectionValue.self) ?? (child.id.base as? SelectionValue)
                let selected = tag.map { atual.contains($0) } ?? false
                child
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.vertical, 3).padding(.horizontal, 6)
                    .background(
                        RoundedRectangle(cornerRadius: 5)
                            .fill(selected ? Color.accentColor.opacity(0.85)
                                  : (style.alternates && i % 2 == 1 ? Color.gray.opacity(0.08) : Color.clear)))
                    .contentShape(Rectangle())
                    .onTapGesture {
                        guard let tag else { return }
                        if let multiple { multiple.wrappedValue = [tag] }
                        if let single { single.wrappedValue = tag }
                    }
            }
        }
    }
}

@available(macOS 10.15, *)
extension List where SelectionValue == Never {
    public init(@ViewBuilder content: () -> Content) { self.content = content() }
}

// MARK: - TabView

private struct MOSTabSelectionKey: EnvironmentKey {
    static var defaultValue: Int { -1 }
}

extension EnvironmentValues {
    var mosTabSelection: Int {
        get { self[MOSTabSelectionKey.self] }
        set { self[MOSTabSelectionKey.self] = newValue }
    }
}

final class MOSTabBuild {
    nonisolated(unsafe) static var stack: [MOSTabBuild] = []
    var next = 0
    var labels: [AnyView] = []
    func take() -> Int {
        let i = next
        next += 1
        return i
    }
}

struct MOSTabPage<Content: View>: View {
    var index: Int
    var content: Content
    @Environment(\.mosTabSelection) private var selection: Int

    var body: some View {
        if index < 0 || selection < 0 || selection == index {
            content
        }
    }
}

private struct MOSTabBar: View {
    var labels: [AnyView]
    var index: Int
    var current: Int
    var select: (Int) -> Void

    var body: some View {
        if index < labels.count {
            HStack(spacing: 8) {
                labels[index]
                    .padding(.horizontal, 8)
                    .background(index == current ? Color.gray.opacity(0.25) : Color.white.opacity(0))
                    .contentShape(Rectangle())
                    .onTapGesture { select(index) }
                MOSTabBar(labels: labels, index: index + 1, current: current, select: select)
            }
        }
    }
}

/// A seleção de uma TabView guardada como Binding não opcional: só assim o Binding entra como DynamicProperty e o corpo
/// da TabView vê a troca feita por fora (um botão que muda o @State do app). Sem binding, fica um constante nil.
extension Hashable {
    var _mosOpcional: Self? {
        get { self }
        set { if let novo = newValue { self = novo } }
    }
}

@available(macOS 10.15, *)
public struct TabView<SelectionValue, Content>: View where SelectionValue: Hashable, Content: View {
    var content: Content
    var labels: [AnyView]
    var selecao: Binding<SelectionValue?>
    var temSelecao: Bool
    /// o valor de cada aba, na ordem da barra (abas criadas com `Tab(value:)`); vazio nas abas por índice
    var valores: [AnyHashable?] = []
    @State private var local = 0

    static func _mosSelecao(_ b: Binding<SelectionValue>?) -> (Binding<SelectionValue?>, Bool) {
        guard let b else { return (.constant(nil), false) }
        return (b[dynamicMember: \SelectionValue._mosOpcional], true)
    }

    init(_mosContent content: Content, labels: [AnyView], selection: Binding<SelectionValue>?, valores: [AnyHashable?]) {
        self.content = content
        self.labels = labels
        (self.selecao, self.temSelecao) = Self._mosSelecao(selection)
        self.valores = valores
    }

    private var current: Int {
        let l = local
        guard temSelecao, let atual = selecao.wrappedValue else { return l }
        if !valores.isEmpty {
            let a = AnyHashable(atual)
            return valores.firstIndex { $0 == a } ?? l
        }
        if let value = atual as? Int { return value }
        return l
    }

    private func select(_ i: Int) {
        local = i
        guard temSelecao else { return }
        if !valores.isEmpty {
            if i < valores.count, let v = valores[i]?.base as? SelectionValue { selecao.wrappedValue = v }
        } else if let value = i as? SelectionValue {
            selecao.wrappedValue = value
        }
    }

    /// Como no macOS: a TabView ocupa todo o espaço que recebe, a barra fica no alto e centralizada, e a página da aba
    /// atual fica centralizada no resto (antes a TabView encolhia ao tamanho do conteúdo e a página colava na barra).
    public var body: some View {
        VStack(spacing: 0) {
            if !labels.isEmpty {
                MOSTabBar(labels: labels, index: 0, current: current, select: select)
                    .padding(.vertical, 6)
                    .frame(maxWidth: .infinity)
            }
            ZStack {
                content.environment(\.mosTabSelection, current)
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
        }
    }
}

@available(macOS 10.15, *)
extension TabView where SelectionValue == Int {
    public init(@ViewBuilder content: () -> Content) {
        let build = MOSTabBuild()
        MOSTabBuild.stack.append(build)
        self.content = content()
        MOSTabBuild.stack.removeLast()
        self.labels = build.labels
        (self.selecao, self.temSelecao) = Self._mosSelecao(nil)
    }

    public init(selection: Binding<Int>, @ViewBuilder content: () -> Content) {
        let build = MOSTabBuild()
        MOSTabBuild.stack.append(build)
        self.content = content()
        MOSTabBuild.stack.removeLast()
        self.labels = build.labels
        (self.selecao, self.temSelecao) = Self._mosSelecao(selection)
    }
}

@available(macOS 10.15, *)
extension TabView {
    /// Seleção de qualquer tipo. O mOS só liga o binding quando o valor é Int (o índice da aba); com outro tipo a
    /// troca de aba fica local, porque a TabView do mOS não lê o `.tag` de cada aba.
    public init(selection: Binding<SelectionValue>?, @ViewBuilder content: () -> Content) {
        let build = MOSTabBuild()
        MOSTabBuild.stack.append(build)
        self.content = content()
        MOSTabBuild.stack.removeLast()
        self.labels = build.labels
        (self.selecao, self.temSelecao) = Self._mosSelecao(selection)
    }
}

@available(macOS 10.15, *)
extension View {
    public func tabItem<V>(@ViewBuilder _ label: () -> V) -> some View where V: View {
        let index: Int
        if let build = MOSTabBuild.stack.last {
            index = build.take()
            build.labels.append(AnyView(label()))
        } else {
            index = -1
        }
        return MOSTabPage(index: index, content: self)
    }
}

// MARK: - popover

@available(macOS 10.15, *)
public enum PopoverAttachmentAnchor {
    case rect(Anchor<CGRect>.Source)
    case point(UnitPoint)
}

private func mosPopoverEdge(_ edge: Edge) -> Int {
    if edge == .bottom { return 1 }
    if edge == .leading { return 2 }
    if edge == .trailing { return 3 }
    return 0
}

private struct MOSPopoverCard<Pop: View>: View {
    @Binding var isPresented: Bool
    var edge: Edge
    var pop: () -> Pop

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            pop()
            Button("Fechar") { isPresented = false }
        }
        .padding(12)
        .background(RoundedRectangle(cornerRadius: 10).fill(Color.white))
    }
}

@available(macOS 10.15, *)
extension View {
    public func popover<Content>(
        isPresented: Binding<Bool>,
        attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds),
        arrowEdge: Edge = .top,
        @ViewBuilder content: @escaping () -> Content
    ) -> some View where Content: View {
        MOSPopoverLayer(base: self, isPresented: isPresented, anchor: attachmentAnchor, edge: arrowEdge, pop: content)
    }
}

private struct MOSPopoverLayer<Base: View, Pop: View>: View {
    var base: Base
    @Binding var isPresented: Bool
    var anchor: PopoverAttachmentAnchor
    var edge: Edge
    var pop: () -> Pop

    var body: some View {
        let native = MOSPopoverHook.presenter
        let showCard = native?.replacesCard != true
        return ZStack(alignment: .topLeading) {
            base
            if isPresented {
                if native != nil {
                    Color.white.opacity(0)
                        .onAppear { presentNative() }
                        .onDisappear { MOSPopoverHook.presenter?.dismiss() }
                }
                if showCard {
                    Color.white.opacity(0.001)
                        .contentShape(Rectangle())
                        .onTapGesture { isPresented = false }
                    MOSPopoverCard(isPresented: $isPresented, edge: edge, pop: pop)
                }
            }
        }
    }

    private func presentNative() {
        let request = MOSPopoverRequest(anchor: .zero, edge: mosPopoverEdge(edge), dismiss: { isPresented = false })
        MOSPopoverHook.presenter?.present(request)
        _ = anchor
    }
}

// MARK: - glassEffect

@available(macOS 14.0, *)
public struct Glass {
    public enum Style {
        case regular
        case clear
        case identity
    }
    public var style: Style
    public var tint: Color?
    public var interactive: Bool

    public init(_ style: Style = .regular) {
        self.style = style
        tint = nil
        interactive = true
    }

    public func tint(_ color: Color?) -> Glass {
        var copy = self
        copy.tint = color
        return copy
    }

    public func interactive(_ on: Bool = true) -> Glass {
        var copy = self
        copy.interactive = on
        return copy
    }

    public static var regular: Glass { Glass(.regular) }
    public static var clear: Glass { Glass(.clear) }
    public static var identity: Glass { Glass(.identity) }
}

private func mosGlassFill(clear: Bool) -> (Color, CGFloat) {
    var r = 0.0, g = 0.0, b = 0.0, a = 0.0, radius = 0.0
    var fallback: Int32 = 0, samples: Int32 = 0
    mos_sui_glass_fallback(&r, &g, &b, &a, &radius, &fallback, &samples)
    let alpha = clear ? 0.28 : a
    return (Color.white.opacity(alpha), CGFloat(radius))
}

@available(macOS 14.0, *)
private struct MOSGlass<Content: View>: View {
    var glass: Glass
    var content: Content

    var body: some View {
        if glass.style == .identity {
            content
        } else {
            let fill = mosGlassFill(clear: glass.style == .clear)
            let color = glass.tint?.opacity(0.55) ?? fill.0
            content.background(RoundedRectangle(cornerRadius: fill.1).fill(color))
        }
    }
}

@available(macOS 14.0, *)
extension View {
    /// Vidro chapado. Não lê os pixels de trás: samples_backdrop fica 0.
    public func glassEffect(_ glass: Glass = .regular) -> some View {
        MOSGlass(glass: glass, content: self)
    }

    /// A forma é aceita para o binário linkar. O desenho continua o retângulo do fallback.
    public func glassEffect<S: Shape>(_ glass: Glass = .regular, in shape: S) -> some View {
        MOSGlass(glass: glass, content: self)
    }
}

@available(macOS 14.0, *)
public struct GlassEffectContainer<Content: View>: View {
    public var spacing: CGFloat
    public var content: Content

    public init(spacing: CGFloat? = nil, @ViewBuilder content: () -> Content) {
        self.spacing = spacing ?? 0
        self.content = content()
    }

    /// O espaçamento fica guardado. Não há amostragem compartilhada entre os filhos.
    public var body: some View { content }
}
#endif
