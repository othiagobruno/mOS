// mOS — ScrollViewReader/ScrollViewProxy e os modificadores de rolagem do macOS 13/14 (scrollIndicators, contentMargins,
// defaultScrollAnchor, scrollPosition(id:), scrollBounceBehavior, scrollTargetLayout/Behavior), com as assinaturas da
// Apple. O upstream OpenSwiftUI não os tem.
//
// Como o scrollTo acha o alvo: o ScrollViewReader põe no ambiente um registro (_MOSScrollTargets, Core/MOSScrollTargets
// .swift); cada `.id(_:)` dentro dele anota o próprio quadro global a cada render (IDView substituído) e cada ScrollView
// do mOS anota o seu slot. O scrollTo escolhe o ScrollView mais interno que contém o alvo e muda o offset dele, como a
// Apple: com âncora, alinha o ponto da âncora do alvo ao mesmo ponto do viewport; sem âncora, rola o mínimo para o alvo
// ficar visível. Limites medidos só por compilação: só ids dados com `.id(_:)` viram alvo (os ids de ForEach sem
// `.id(_:)` não), e o scrollTo antes do primeiro render não acha nada (o quadro ainda não foi anotado).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import CoreGraphics
import Foundation

// MARK: - ScrollViewProxy / ScrollViewReader

/// Um proxy que rola, por programa, a ScrollView mais próxima dentro do ScrollViewReader.
@available(macOS 11.0, *)
public struct ScrollViewProxy {
    var targets: _MOSScrollTargets?
    var bump: (() -> Void)?

    /// Rola a ScrollView que contém a view de id `id` até ela.
    /// - Parameter anchor: o ponto da view alvo alinhado ao mesmo ponto do viewport; `nil` rola o mínimo necessário.
    public func scrollTo<ID>(_ id: ID, anchor: UnitPoint? = nil) where ID: Hashable {
        guard let targets, let frame = targets.frames[AnyHashable(id)] else { return }
        guard let slot = mosScrollSlot(containing: frame, in: targets) else { return }
        var next = slot.offset
        let contentY = frame.minY - slot.frame.minY + slot.measuredOffset.y
        let contentX = frame.minX - slot.frame.minX + slot.measuredOffset.x
        if slot.vertical {
            next.y = mosScrollTarget(contentY, frame.height, slot.viewport.height, slot.content.height, slot.offset.y, anchor?.y)
        }
        if slot.horizontal {
            next.x = mosScrollTarget(contentX, frame.width, slot.viewport.width, slot.content.width, slot.offset.x, anchor?.x)
        }
        guard next != slot.offset else { return }
        slot.offset = next
        bump?()
    }
}

/// Uma view que dá ao conteúdo um ScrollViewProxy para rolar as ScrollView de dentro por programa.
@available(macOS 11.0, *)
public struct ScrollViewReader<Content>: View where Content: View {
    public var content: (ScrollViewProxy) -> Content
    @State private var targets = _MOSScrollTargets()
    @State private var generation = 0

    public init(@ViewBuilder content: @escaping (ScrollViewProxy) -> Content) {
        self.content = content
    }

    public var body: some View {
        let gen = $generation
        let proxy = ScrollViewProxy(targets: targets, bump: { gen.wrappedValue &+= 1 })
        content(proxy)
            .environment(\._mosScrollTargets, targets)
            .environment(\._mosScrollGeneration, generation)
    }
}

/// A ScrollView mais interna cujo conteúdo (no último render) contém o centro do alvo.
private func mosScrollSlot(containing frame: CGRect, in targets: _MOSScrollTargets) -> MOSScrollSlot? {
    targets.slots.removeAll { $0.object == nil }
    let slots = targets.slots.compactMap { $0.object as? MOSScrollSlot }
    let center = CGPoint(x: frame.midX, y: frame.midY)
    let hits = slots.filter { s in
        let r = CGRect(x: s.frame.minX - s.measuredOffset.x, y: s.frame.minY - s.measuredOffset.y,
                       width: max(s.content.width, s.viewport.width), height: max(s.content.height, s.viewport.height))
        return r.contains(center)
    }
    return hits.min { $0.viewport.width * $0.viewport.height < $1.viewport.width * $1.viewport.height }
        ?? (slots.count == 1 ? slots[0] : nil)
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

// MARK: - ambiente das ScrollView do mOS

private struct MOSScrollGenerationKey: EnvironmentKey { static var defaultValue: Int { 0 } }
private struct MOSScrollIndicatorsKey: EnvironmentKey {
    static var defaultValue: (vertical: ScrollIndicatorVisibility, horizontal: ScrollIndicatorVisibility) { (.automatic, .automatic) }
}
private struct MOSScrollMarginsKey: EnvironmentKey { static var defaultValue: EdgeInsets { EdgeInsets() } }
private struct MOSScrollAnchorKey: EnvironmentKey { static var defaultValue: UnitPoint? { nil } }

extension EnvironmentValues {
    /// muda a cada scrollTo, para o ScrollView de dentro do leitor ser avaliado de novo com o offset novo
    var _mosScrollGeneration: Int {
        get { self[MOSScrollGenerationKey.self] }
        set { self[MOSScrollGenerationKey.self] = newValue }
    }
    var _mosScrollIndicators: (vertical: ScrollIndicatorVisibility, horizontal: ScrollIndicatorVisibility) {
        get { self[MOSScrollIndicatorsKey.self] }
        set { self[MOSScrollIndicatorsKey.self] = newValue }
    }
    var _mosScrollContentMargins: EdgeInsets {
        get { self[MOSScrollMarginsKey.self] }
        set { self[MOSScrollMarginsKey.self] = newValue }
    }
    var _mosDefaultScrollAnchor: UnitPoint? {
        get { self[MOSScrollAnchorKey.self] }
        set { self[MOSScrollAnchorKey.self] = newValue }
    }
}

// MARK: - indicadores

/// A visibilidade dos indicadores de rolagem.
@available(macOS 13.0, *)
public struct ScrollIndicatorVisibility: Equatable {
    enum Role: Equatable { case automatic, visible, hidden, never }
    var role: Role

    /// Visível conforme a plataforma (no mOS: visível).
    public static var automatic: ScrollIndicatorVisibility { ScrollIndicatorVisibility(role: .automatic) }
    /// Visível.
    public static var visible: ScrollIndicatorVisibility { ScrollIndicatorVisibility(role: .visible) }
    /// Escondido (na Apple pode aparecer com o trackpad; no mOS fica escondido).
    public static var hidden: ScrollIndicatorVisibility { ScrollIndicatorVisibility(role: .hidden) }
    /// Nunca mostrado.
    public static var never: ScrollIndicatorVisibility { ScrollIndicatorVisibility(role: .never) }

    var shows: Bool { role == .automatic || role == .visible }
}

@available(macOS 13.0, *)
extension View {
    /// A visibilidade dos indicadores das ScrollView de dentro, nos eixos dados.
    public func scrollIndicators(_ visibility: ScrollIndicatorVisibility, axes: Axis.Set = [.vertical, .horizontal]) -> some View {
        transformEnvironment(\._mosScrollIndicators) { v in
            if axes.contains(.vertical) { v.vertical = visibility }
            if axes.contains(.horizontal) { v.horizontal = visibility }
        }
    }
}

// MARK: - quique

/// Se a ScrollView quica quando o conteúdo é menor que ela.
@available(macOS 13.3, *)
public struct ScrollBounceBehavior: Equatable {
    enum Role: Equatable { case automatic, always, basedOnSize }
    var role: Role
    public static var automatic: ScrollBounceBehavior { ScrollBounceBehavior(role: .automatic) }
    public static var always: ScrollBounceBehavior { ScrollBounceBehavior(role: .always) }
    public static var basedOnSize: ScrollBounceBehavior { ScrollBounceBehavior(role: .basedOnSize) }
}

@available(macOS 13.3, *)
extension View {
    /// O comportamento de quique das ScrollView de dentro. A rolagem do mOS não quica (o offset fica preso entre 0 e
    /// conteúdo - viewport), então todos os valores dão o mesmo resultado que `.basedOnSize` sem quique.
    public func scrollBounceBehavior(_ behavior: ScrollBounceBehavior, axes: Axis.Set = [.vertical]) -> some View {
        self
    }
}

// MARK: - margens do conteúdo

/// Onde entram as margens de `contentMargins`.
@available(macOS 14.0, *)
public struct ContentMarginPlacement {
    enum Role { case automatic, scrollContent, scrollIndicators }
    var role: Role
    /// Conteúdo e indicadores (no mOS: o conteúdo).
    public static var automatic: ContentMarginPlacement { ContentMarginPlacement(role: .automatic) }
    /// Só o conteúdo rolável.
    public static var scrollContent: ContentMarginPlacement { ContentMarginPlacement(role: .scrollContent) }
    /// Só os indicadores (o polegar do mOS não usa margem: sem efeito).
    public static var scrollIndicators: ContentMarginPlacement { ContentMarginPlacement(role: .scrollIndicators) }
}

@available(macOS 14.0, *)
extension View {
    /// Margens em volta do conteúdo das ScrollView de dentro; `nil` usa a margem padrão (no mOS, 0).
    public func contentMargins(_ edges: Edge.Set = .all, _ length: CGFloat?, for placement: ContentMarginPlacement = .automatic) -> some View {
        let l = length ?? 0
        return contentMargins(edges, EdgeInsets(top: l, leading: l, bottom: l, trailing: l), for: placement)
    }

    /// Margens em volta do conteúdo das ScrollView de dentro.
    public func contentMargins(_ edges: Edge.Set = .all, _ insets: EdgeInsets, for placement: ContentMarginPlacement = .automatic) -> some View {
        transformEnvironment(\._mosScrollContentMargins) { m in
            guard placement.role != .scrollIndicators else { return }
            if edges.contains(.top) { m.top = insets.top }
            if edges.contains(.leading) { m.leading = insets.leading }
            if edges.contains(.bottom) { m.bottom = insets.bottom }
            if edges.contains(.trailing) { m.trailing = insets.trailing }
        }
    }

    /// A mesma margem em todas as bordas do conteúdo das ScrollView de dentro.
    public func contentMargins(_ length: CGFloat, for placement: ContentMarginPlacement = .automatic) -> some View {
        contentMargins(.all, EdgeInsets(top: length, leading: length, bottom: length, trailing: length), for: placement)
    }
}

// MARK: - âncora inicial

/// Para que serve uma âncora de `defaultScrollAnchor(_:for:)`.
@available(macOS 15.0, *)
public struct ScrollAnchorRole: Hashable {
    enum Role: Hashable { case initialOffset, sizeChanges, alignment }
    var role: Role
    public static var initialOffset: ScrollAnchorRole { ScrollAnchorRole(role: .initialOffset) }
    public static var sizeChanges: ScrollAnchorRole { ScrollAnchorRole(role: .sizeChanges) }
    public static var alignment: ScrollAnchorRole { ScrollAnchorRole(role: .alignment) }
}

@available(macOS 14.0, *)
extension View {
    /// Onde as ScrollView de dentro começam (por exemplo `.bottom` para começar no fim). O mOS aplica a âncora na
    /// primeira vez que mede o conteúdo.
    public func defaultScrollAnchor(_ anchor: UnitPoint?) -> some View {
        environment(\._mosDefaultScrollAnchor, anchor)
    }

    /// A âncora por papel. No mOS só o deslocamento inicial é aplicado (`.sizeChanges` e `.alignment` não mudam nada).
    @available(macOS 15.0, *)
    public func defaultScrollAnchor(_ anchor: UnitPoint?, for role: ScrollAnchorRole) -> some View {
        transformEnvironment(\._mosDefaultScrollAnchor) { if role == .initialOffset { $0 = anchor } }
    }
}

// MARK: - posição e alvos

@available(macOS 14.0, *)
extension View {
    /// Liga um id à posição da ScrollView: quando o binding muda, rola até a view com aquele `.id(_:)`.
    /// No mOS o caminho é de mão única: rolar com a roda não atualiza o binding.
    public func scrollPosition<ID>(id: Binding<ID?>, anchor: UnitPoint? = nil) -> some View where ID: Hashable {
        ScrollViewReader { proxy in
            self.onChange(of: id.wrappedValue) { value in
                if let value { proxy.scrollTo(value, anchor: anchor) }
            }
        }
    }

    /// Marca o layout cujas views são os alvos de `scrollTargetBehavior`. No mOS os alvos já são as views com
    /// `.id(_:)`: sem efeito.
    public func scrollTargetLayout(isEnabled: Bool = true) -> some View {
        self
    }

    /// O comportamento de parada da rolagem. A rolagem do mOS para onde a roda deixa: sem efeito.
    public func scrollTargetBehavior<T>(_ behavior: T) -> some View where T: ScrollTargetBehavior {
        self
    }
}

/// Um tipo que define onde a rolagem para. No mOS os comportamentos não mudam a rolagem (stub honesto: a roda manda).
@available(macOS 14.0, *)
public protocol ScrollTargetBehavior {}

/// Para a rolagem alinhada às views do layout alvo (no mOS: sem efeito).
@available(macOS 14.0, *)
public struct ViewAlignedScrollTargetBehavior: ScrollTargetBehavior {
    /// Quantas views uma rolagem pode passar.
    public struct LimitBehavior {
        enum Role { case automatic, always, never, alwaysByFew, alwaysByOne }
        var role: Role
        public static var automatic: LimitBehavior { LimitBehavior(role: .automatic) }
        public static var always: LimitBehavior { LimitBehavior(role: .always) }
        public static var never: LimitBehavior { LimitBehavior(role: .never) }
        @available(macOS 15.0, *)
        public static var alwaysByFew: LimitBehavior { LimitBehavior(role: .alwaysByFew) }
        @available(macOS 15.0, *)
        public static var alwaysByOne: LimitBehavior { LimitBehavior(role: .alwaysByOne) }
    }

    var limitBehavior: LimitBehavior

    public init(limitBehavior: LimitBehavior = .automatic) {
        self.limitBehavior = limitBehavior
    }
}

/// Para a rolagem em páginas do tamanho do viewport (no mOS: sem efeito).
@available(macOS 14.0, *)
public struct PagingScrollTargetBehavior: ScrollTargetBehavior {
    public init() {}
}

@available(macOS 14.0, *)
extension ScrollTargetBehavior where Self == ViewAlignedScrollTargetBehavior {
    public static var viewAligned: ViewAlignedScrollTargetBehavior { ViewAlignedScrollTargetBehavior() }
    public static func viewAligned(limitBehavior: ViewAlignedScrollTargetBehavior.LimitBehavior) -> ViewAlignedScrollTargetBehavior {
        ViewAlignedScrollTargetBehavior(limitBehavior: limitBehavior)
    }
}

@available(macOS 14.0, *)
extension ScrollTargetBehavior where Self == PagingScrollTargetBehavior {
    public static var paging: PagingScrollTargetBehavior { PagingScrollTargetBehavior() }
}
#endif
