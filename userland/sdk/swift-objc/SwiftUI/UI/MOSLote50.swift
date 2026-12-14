// mOS — lote 50 do SwiftUI: nomes que os apps do corpus importam (docs/swiftui-imports-faltam.tsv) e que o mOS ainda
// não exportava, com as assinaturas do SDK. Vários são SPI da Apple (só estão no SwiftUI.tbd). Tudo é geral, para
// qualquer app:
//  - modificadores de lista, formulário, rolagem e busca sem equivalente no mOS (a lista, o formulário e a rolagem do mOS
//    não têm margem configurável, efeito de borda nem vibração): devolvem a view sem mudança;
//  - swipeActions com isPresented e com estilo: o mesmo das ações de deslizar sem esses parâmetros;
//  - alert com conteúdo auxiliar: o alerta com título, ações e mensagem (o conteúdo auxiliar fica de fora);
//  - formSheet: uma sheet; bar_v1: um safeAreaInset na borda pedida;
//  - textSizing: o ambiente textSizing que o Text já lê no layout;
//  - sharingServices fica de fora: o AppKit do mOS não tem NSSharingService;
//  - acessibilidade: o atributo personalizado, o tipo de automação e o subrole não têm leitor no mOS e não mudam o nó;
//  - LazyState2: um @State cujo valor inicial é calculado só no primeiro acesso;
//  - GridItem: Equatable.
public import Foundation
public import CoreGraphics
public import OpenSwiftUICore
@_spi(Private) import OpenSwiftUICore

// MARK: - View

@available(macOS 13.0, *)
extension View {
    nonisolated public func formInsets(_ edges: Edge.Set, _ length: CGFloat) -> some View { self }
    nonisolated public func listPadding(_ edges: Edge.Set, _ length: CGFloat) -> some View { self }
    nonisolated public func fixedSidebar(_ fixed: Bool) -> some View { self }
    nonisolated public func listHasStackBehavior() -> some View { self }
    nonisolated public func listHasLazyStackBehavior() -> some View { self }
    nonisolated public func searchVibrancyEnabled(_ enabled: Bool) -> some View { self }
    nonisolated public func _textSelectionGroup_v1() -> some View { self }
    nonisolated public func listSectionCornerRadius(_ radius: CGFloat?) -> some View { self }
    nonisolated public func scrollEdgeEffectDisabled(_ disabled: Bool = true, for edges: Edge.Set) -> some View { self }
    nonisolated public func scrollEdgeEffectDisabled(_ disabled: Bool = true) -> some View { self }
    nonisolated public func interactiveResizeDisabled(_ disabled: Bool = true) -> some View { self }
    nonisolated public func navigationDestinationScope() -> some View { self }
    nonisolated public func scrollIndicatorsAlwaysOverlayContent(_ overlay: Bool) -> some View { self }
    nonisolated public func onReselect(isEnabled: Bool = true, perform action: (() -> Void)?) -> some View { self }
    nonisolated public func onSearchTextClear(_ action: @escaping () -> Void) -> some View { self }
    nonisolated public func scrollContentBackground<S>(_ style: S?) -> some View where S: ShapeStyle { self }
    nonisolated public func contextAction<I>(forSelectionType itemType: I.Type = I.self,
                                             action: @escaping (Set<I>) -> Void) -> some View where I: Hashable { self }

    @_spi(Private) nonisolated public func textSizing(_ sizing: Text.Sizing) -> some View {
        environment(\.textSizing, sizing)
    }

    nonisolated public func swipeActions<T>(edge: HorizontalEdge = .trailing, allowsFullSwipe: Bool = true,
                                            isPresented: Binding<Bool>?,
                                            @ViewBuilder content: () -> T) -> some View where T: View {
        swipeActions(edge: edge, allowsFullSwipe: allowsFullSwipe, content: content)
    }

    nonisolated public func swipeActions<T>(edge: HorizontalEdge = .trailing, allowsFullSwipe: Bool = true,
                                            style: SwipeActionsStyle,
                                            @ViewBuilder content: () -> T) -> some View where T: View {
        swipeActions(edge: edge, allowsFullSwipe: allowsFullSwipe, content: content)
    }

    nonisolated public func alert<A, M, C>(_ title: Text, isPresented: Binding<Bool>,
                                           @ViewBuilder actions: () -> A, @ViewBuilder message: () -> M,
                                           @ViewBuilder auxiliaryContent: () -> C) -> some View
    where A: View, M: View, C: View {
        alert(title, isPresented: isPresented, actions: actions, message: message)
    }

    nonisolated public func formSheet<Content>(isPresented: Binding<Bool>,
                                               @ViewBuilder content: @escaping () -> Content) -> some View where Content: View {
        sheet(isPresented: isPresented, content: content)
    }

    nonisolated public func bar_v1<Content>(edge: VerticalEdge, alignment: HorizontalAlignment = .center,
                                            spacing: CGFloat? = nil,
                                            @ViewBuilder content: () -> Content) -> some View where Content: View {
        safeAreaInset(edge: edge, alignment: alignment, spacing: spacing, content: content)
    }

    nonisolated public func accessibilityAutomationType(_ type: UInt64) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityAddTraits([])
    }
    nonisolated public func accessibilityCustomAttribute(_ name: String, value: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityAddTraits([])
    }
}

@available(macOS 13.0, *)
extension ModifiedContent where Modifier == AccessibilityAttachmentModifier {
    nonisolated public func accessibilityAutomationType(_ type: UInt64) -> ModifiedContent<Content, AccessibilityAttachmentModifier> { self }
    nonisolated public func accessibilityCustomAttribute(_ name: String, value: String) -> ModifiedContent<Content, AccessibilityAttachmentModifier> { self }
    nonisolated public func accessibilityCustomAttribute(_ name: String, value: Bool) -> ModifiedContent<Content, AccessibilityAttachmentModifier> { self }
    nonisolated public func accessibilityCustomAttribute(_ name: String, value: NSObject) -> ModifiedContent<Content, AccessibilityAttachmentModifier> { self }
}

/// O estilo das ações de deslizar (SPI do SDK). As ações de deslizar do mOS têm um desenho só.
public struct SwipeActionsStyle: Sendable, Equatable {
    var raio: CGFloat?
    public static var automatic: SwipeActionsStyle { SwipeActionsStyle(raio: nil) }
    public static var standard: SwipeActionsStyle { SwipeActionsStyle(raio: 0) }
    public static var rounded: SwipeActionsStyle { SwipeActionsStyle(raio: 8) }
    public static func rounded(radius: CGFloat) -> SwipeActionsStyle { SwipeActionsStyle(raio: radius) }
}

// MARK: - Scene

@available(macOS 13.0, *)
extension Scene {
    nonisolated public func defaultVisibility(_ visibility: Visibility) -> some Scene { self }
    nonisolated public func windowShouldClose(_ shouldClose: @escaping () -> Bool) -> some Scene { self }
    nonisolated public func accessibilityIdentifier(_ identifier: String, isEnabled: Bool = true) -> some Scene { self }
}

// MARK: - EnvironmentValues

extension EnvironmentValues {
    /// Se a view está numa sheet apresentada. As sheets do mOS não marcam o ambiente: falso.
    public var isSheetPresented: Bool { false }
    /// O estilo de primeiro plano que vale aqui, com o padrão quando nenhum foi posto.
    public var effectiveForegroundStyle: AnyShapeStyle { _effectiveForegroundStyle }
}

// MARK: - LazyState2

/// Um @State cujo valor inicial só é calculado no primeiro acesso.
@propertyWrapper
public struct LazyState2<Value>: DynamicProperty {
    final class Caixa {
        var valor: Value?
        let inicial: () -> Value
        init(_ inicial: @escaping () -> Value) { self.inicial = inicial }
        var atual: Value {
            get { if let valor { return valor }; let v = inicial(); valor = v; return v }
            set { valor = newValue }
        }
    }
    @State private var caixa: Caixa

    public init(wrappedValue: @autoclosure @escaping () -> Value) {
        _caixa = State(initialValue: Caixa(wrappedValue))
    }

    public var wrappedValue: Value {
        get { caixa.atual }
        nonmutating set { caixa.atual = newValue; _caixa.wrappedValue = caixa }
    }

    public var projectedValue: Binding<Value> {
        let c = caixa
        return Binding(get: { c.atual }, set: { c.atual = $0 })
    }
}

// MARK: - GridItem

extension GridItem.Size: Equatable {
    public static func == (a: GridItem.Size, b: GridItem.Size) -> Bool {
        switch (a, b) {
        case let (.fixed(x), .fixed(y)): return x == y
        case let (.flexible(a1, a2), .flexible(b1, b2)): return a1 == b1 && a2 == b2
        case let (.adaptive(a1, a2), .adaptive(b1, b2)): return a1 == b1 && a2 == b2
        default: return false
        }
    }
}

extension GridItem: Equatable {
    public static func == (a: GridItem, b: GridItem) -> Bool {
        a.size == b.size && a.spacing == b.spacing && a.alignment == b.alignment
    }
}
