// mOS — ScrollViewReader/ScrollViewProxy e os modificadores de rolagem do macOS 13/14 (scrollIndicators, contentMargins,
// defaultScrollAnchor, scrollPosition(id:), scrollBounceBehavior, scrollTargetLayout/Behavior), com as assinaturas da
// Apple. O upstream OpenSwiftUI não os tem. Como no SwiftUI.swiftinterface, o ScrollViewReader é @frozen com só o
// closure `content` (o init é inline no app) e o proxy é opaco: o estado do leitor mora numa view interna do corpo.
//
// Como o scrollTo acha o alvo: o corpo do ScrollViewReader põe no ambiente um registro (_MOSScrollTargets,
// Core/MOSScrollTargets.swift); cada `.id(_:)` dentro dele anota o próprio quadro global a cada render e cada ScrollView
// do mOS anota o seu slot. O quadro também pode vir do registro global do IDView (MOSIDFrames, Core/MOSIDFrames.swift),
// que vale para a janela inteira. O scrollTo escolhe o ScrollView mais interno que contém o alvo e muda o offset dele
// (MOSScrollHub.scroll, UI/MOSContainers.swift), como a Apple: com âncora, alinha o ponto da âncora do alvo ao mesmo
// ponto do viewport; sem âncora, rola o mínimo para o alvo ficar visível. Limites medidos só por compilação: só ids
// dados com `.id(_:)` viram alvo (os ids de ForEach sem `.id(_:)` não), e o scrollTo antes do primeiro render não acha
// nada (o quadro ainda não foi anotado).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import CoreGraphics
import Foundation

// MARK: - ScrollViewProxy / ScrollViewReader

/// Um proxy que rola, por programa, a ScrollView mais próxima dentro do ScrollViewReader.
@available(macOS 11.0, *)
public struct ScrollViewProxy {
    var targets: _MOSScrollTargets?

    init(targets: _MOSScrollTargets? = nil) {
        self.targets = targets
    }

    /// Rola a ScrollView que contém a view de id `id` até ela.
    /// - Parameter anchor: o ponto da view alvo alinhado ao mesmo ponto do viewport; `nil` rola o mínimo necessário.
    public func scrollTo<ID>(_ id: ID, anchor: UnitPoint? = nil) where ID: Hashable {
        let key = AnyHashable(id)
        if let targets, let frame = targets.frames[key] {
            targets.slots.removeAll { $0.object == nil }
            let slots = targets.slots.compactMap { $0.object as? MOSScrollSlot }
            if MOSScrollHub.scroll(toGlobal: frame, anchor: anchor, in: slots.isEmpty ? nil : slots) { return }
        }
        guard let frame = MOSIDFrames.frames[key] else { return }
        MOSScrollHub.scroll(toGlobal: frame, anchor: anchor)
    }
}

/// Uma view que dá ao conteúdo um ScrollViewProxy para rolar as ScrollView de dentro por programa.
@available(macOS 11.0, *)
@frozen
public struct ScrollViewReader<Content>: View where Content: View {
    public var content: (ScrollViewProxy) -> Content

    @inlinable
    public init(@ViewBuilder content: @escaping (ScrollViewProxy) -> Content) {
        self.content = content
    }

    public var body: some View {
        _MOSScrollReaderBody(content: content)
    }
}

/// O estado do ScrollViewReader (o registro de alvos), fora do layout @frozen da struct pública.
private struct _MOSScrollReaderBody<Content: View>: View {
    var content: (ScrollViewProxy) -> Content
    @State private var targets = _MOSScrollTargets()

    var body: some View {
        content(ScrollViewProxy(targets: targets))
            .environment(\._mosScrollTargets, targets)
    }
}

// MARK: - ambiente das ScrollView do mOS

private struct MOSScrollIndicatorsKey: EnvironmentKey {
    static var defaultValue: (vertical: ScrollIndicatorVisibility, horizontal: ScrollIndicatorVisibility) { (.automatic, .automatic) }
}
private struct MOSScrollMarginsKey: EnvironmentKey { static var defaultValue: EdgeInsets { EdgeInsets() } }
private struct MOSScrollAnchorKey: EnvironmentKey { static var defaultValue: UnitPoint? { nil } }

extension EnvironmentValues {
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

/// Um tipo que define onde a rolagem para, com os requisitos do SDK. A rolagem do mOS ainda não pergunta ao
/// comportamento (a roda manda); os comportamentos do sistema já calculam o alvo, para quando ela perguntar.
@available(macOS 14.0, *)
public protocol ScrollTargetBehavior {
    func updateTarget(_ target: inout ScrollTarget, context: Self.TargetContext)
    func properties(context: Self.PropertiesContext) -> Self.Properties
    typealias TargetContext = ScrollTargetBehaviorContext
    typealias Properties = ScrollTargetBehaviorProperties
    typealias PropertiesContext = ScrollTargetBehaviorPropertiesContext
    static func _makeInputs(_ behavior: _GraphValue<Self>, inputs: inout _ViewInputs)
    func _updateEnvironment(_ env: inout EnvironmentValues, context: _ScrollTargetBehaviorEnvironmentContext)
}

@available(macOS 14.0, *)
extension ScrollTargetBehavior {
    public static func _makeInputs(_ behavior: _GraphValue<Self>, inputs: inout _ViewInputs) {}
    public func _updateEnvironment(_ env: inout EnvironmentValues, context: _ScrollTargetBehaviorEnvironmentContext) {}
    public func properties(context: Self.PropertiesContext) -> Self.Properties { ScrollTargetBehaviorProperties() }
}

// O ScrollTargetBehaviorContext está em Abi/MOSAbiFatia6.swift.

@available(macOS 15.0, *)
public struct ScrollTargetBehaviorPropertiesContext {
    public internal(set) var environment: EnvironmentValues
    public internal(set) var axes: Axis.Set
}

@available(macOS 15.0, *)
public struct _ScrollTargetBehaviorEnvironmentContext {}

@available(macOS 15.0, *)
public struct ScrollTargetBehaviorProperties: Equatable, Sendable {
    internal var _limita: Bool = false
    @available(macOS, unavailable)
    public var limitsScrolls: Bool {
        get { _limita }
        set { _limita = newValue }
    }
    public init() {}
}

/// Um comportamento qualquer, apagado o tipo.
@available(macOS 14.0, *)
@frozen
public struct AnyScrollTargetBehavior: ScrollTargetBehavior {
    public var base: any ScrollTargetBehavior
    @inlinable public init(_ base: some ScrollTargetBehavior) { self.base = base }
    @inlinable public func updateTarget(_ target: inout ScrollTarget, context: AnyScrollTargetBehavior.TargetContext) {
        base.updateTarget(&target, context: context)
    }
    @inlinable public func _updateEnvironment(_ env: inout EnvironmentValues, context: _ScrollTargetBehaviorEnvironmentContext) {
        base._updateEnvironment(&env, context: context)
    }
    @inlinable public func properties(context: AnyScrollTargetBehavior.PropertiesContext) -> AnyScrollTargetBehavior.Properties {
        base.properties(context: context)
    }
}

/// Para a rolagem alinhada às views do layout alvo.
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
    var anchor: UnitPoint?

    public init(limitBehavior: LimitBehavior = .automatic) {
        self.limitBehavior = limitBehavior
    }
    @available(macOS 26.0, *)
    public init(limitBehavior: LimitBehavior, anchor: UnitPoint?) {
        self.limitBehavior = limitBehavior
        self.anchor = anchor
    }
    @available(macOS 26.0, *)
    public init(anchor: UnitPoint?) {
        self.limitBehavior = .automatic
        self.anchor = anchor
    }

    /// O mOS não tem a lista das views do layout alvo: o alvo fica onde a rolagem pediu, com a âncora pedida.
    public func updateTarget(_ target: inout ScrollTarget, context: ViewAlignedScrollTargetBehavior.TargetContext) {
        if let anchor { target.anchor = anchor }
    }
}

/// Para a rolagem em páginas do tamanho do viewport.
@available(macOS 14.0, *)
public struct PagingScrollTargetBehavior: ScrollTargetBehavior {
    var pageCount: Int?
    public init() {}
    @available(macOS 27.0, *)
    @usableFromInline internal init(pageCount: Int?) { self.pageCount = pageCount }

    /// Arredonda a origem do alvo para a página mais próxima em cada eixo que rola (a velocidade decide o lado).
    public func updateTarget(_ target: inout ScrollTarget, context: PagingScrollTargetBehavior.TargetContext) {
        func pagina(_ v: CGFloat, _ tam: CGFloat, _ vel: CGFloat) -> CGFloat {
            guard tam > 0 else { return v }
            let p = v / tam
            let n = vel > 0 ? p.rounded(.up) : (vel < 0 ? p.rounded(.down) : p.rounded())
            return n * tam
        }
        if context.axes.contains(.horizontal) {
            target.rect.origin.x = pagina(target.rect.origin.x, context.containerSize.width, context.velocity.dx)
        }
        if context.axes.contains(.vertical) {
            target.rect.origin.y = pagina(target.rect.origin.y, context.containerSize.height, context.velocity.dy)
        }
    }
}

@available(macOS 14.0, *)
extension ScrollTargetBehavior where Self == ViewAlignedScrollTargetBehavior {
    public static var viewAligned: ViewAlignedScrollTargetBehavior { ViewAlignedScrollTargetBehavior() }
    public static func viewAligned(limitBehavior: ViewAlignedScrollTargetBehavior.LimitBehavior) -> ViewAlignedScrollTargetBehavior {
        ViewAlignedScrollTargetBehavior(limitBehavior: limitBehavior)
    }
    @available(macOS 26.0, *)
    public static func viewAligned(anchor: UnitPoint?) -> Self { .init(anchor: anchor) }
    @available(macOS 26.0, *)
    public static func viewAligned(limitBehavior: ViewAlignedScrollTargetBehavior.LimitBehavior, anchor: UnitPoint?) -> Self {
        .init(limitBehavior: limitBehavior, anchor: anchor)
    }
}

@available(macOS 14.0, *)
extension ScrollTargetBehavior where Self == PagingScrollTargetBehavior {
    public static var paging: PagingScrollTargetBehavior { PagingScrollTargetBehavior() }
}
#endif
