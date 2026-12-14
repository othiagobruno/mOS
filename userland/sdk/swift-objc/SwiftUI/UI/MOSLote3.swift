// mOS — mais um lote de APIs do SwiftUI.framework com as assinaturas da Apple (o upstream OpenSwiftUI não as tem):
// MenuBarExtra e MenuBarExtraStyle, GroupBoxStyle, Gesture.modifiers, containerRelativeFrame, badge, popover(item:),
// alert(_:isPresented:presenting:...) com LocalizedStringKey, navigationBarBackButtonHidden e modificadores de
// acessibilidade.
//
// Stubs honestos (registrados em docs/frente-swiftui-uikit.md):
// - MenuBarExtra: o mOS não tem item de status na barra de menus para apps; a cena não cria nada.
// - Gesture.modifiers(_:): não confere as teclas modificadoras (o gesto dispara com ou sem elas).
// - badge: o mOS não desenha a contagem nas linhas de lista.
// - acessibilidade: o mOS não tem leitor de tela; os modificadores devolvem a view como está.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import Foundation

// MARK: - MenuBarExtra

@available(macOS 13.0, *)
public struct MenuBarExtra<Label, Content>: Scene where Label: View, Content: View {
    var label: Label
    var content: Content
    var isInserted: Binding<Bool>?

    public init(isInserted: Binding<Bool>, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.content = content()
        self.label = label()
        self.isInserted = isInserted
    }

    public init(@ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.content = content()
        self.label = label()
    }

    public var body: some Scene { _EmptyScene() }
}

@available(macOS 13.0, *)
extension MenuBarExtra where Label == Text {
    public init(_ titleKey: LocalizedStringKey, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content) {
        self.init(isInserted: isInserted, content: content) { Text(titleKey) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(isInserted: isInserted, content: content) { Text(title) }
    }

    public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: () -> Content) {
        self.init(content: content) { Text(titleKey) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(content: content) { Text(title) }
    }
}

@available(macOS 13.0, *)
extension MenuBarExtra where Label == OpenSwiftUI.Label<Text, Image> {
    public init(_ titleKey: LocalizedStringKey, image: String, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content) {
        self.init(isInserted: isInserted, content: content) { OpenSwiftUI.Label(titleKey, image: image) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, image: String, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content)
        where S: StringProtocol {
        self.init(isInserted: isInserted, content: content) { OpenSwiftUI.Label(title, image: image) }
    }

    public init(_ titleKey: LocalizedStringKey, systemImage: String, isInserted: Binding<Bool>,
                @ViewBuilder content: () -> Content) {
        self.init(isInserted: isInserted, content: content) { OpenSwiftUI.Label(titleKey, systemImage: systemImage) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, systemImage: String, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content)
        where S: StringProtocol {
        self.init(isInserted: isInserted, content: content) { OpenSwiftUI.Label(title, systemImage: systemImage) }
    }

    public init(_ titleKey: LocalizedStringKey, image: String, @ViewBuilder content: () -> Content) {
        self.init(content: content) { OpenSwiftUI.Label(titleKey, image: image) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, image: String, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(content: content) { OpenSwiftUI.Label(title, image: image) }
    }

    public init(_ titleKey: LocalizedStringKey, systemImage: String, @ViewBuilder content: () -> Content) {
        self.init(content: content) { OpenSwiftUI.Label(titleKey, systemImage: systemImage) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, systemImage: String, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(content: content) { OpenSwiftUI.Label(title, systemImage: systemImage) }
    }
}

@available(macOS 13.0, *)
public struct _MenuBarExtraValue<Style> where Style: MenuBarExtraStyle {
    init() {}
}

@available(macOS 13.0, *)
public protocol MenuBarExtraStyle {
    associatedtype _Body: View
    func _makeMenuBarExtra(_ value: _MenuBarExtraValue<Self>) -> _MenuBarExtraValue<Self>
}

@available(macOS 13.0, *)
public struct AutomaticMenuBarExtraStyle: MenuBarExtraStyle {
    public typealias _Body = Never
    public init() {}
    public func _makeMenuBarExtra(_ value: _MenuBarExtraValue<Self>) -> _MenuBarExtraValue<Self> { value }
}

@available(macOS 13.0, *)
public struct PullDownMenuBarExtraStyle: MenuBarExtraStyle {
    public typealias _Body = Never
    public init() {}
    public func _makeMenuBarExtra(_ value: _MenuBarExtraValue<Self>) -> _MenuBarExtraValue<Self> { value }
}

@available(macOS 13.0, *)
public struct WindowMenuBarExtraStyle: MenuBarExtraStyle {
    public typealias _Body = Never
    public init() {}
    public func _makeMenuBarExtra(_ value: _MenuBarExtraValue<Self>) -> _MenuBarExtraValue<Self> { value }
}

@available(macOS 13.0, *)
extension MenuBarExtraStyle where Self == AutomaticMenuBarExtraStyle {
    public static var automatic: AutomaticMenuBarExtraStyle { .init() }
}

@available(macOS 13.0, *)
extension MenuBarExtraStyle where Self == PullDownMenuBarExtraStyle {
    public static var menu: PullDownMenuBarExtraStyle { .init() }
}

@available(macOS 13.0, *)
extension MenuBarExtraStyle where Self == WindowMenuBarExtraStyle {
    public static var window: WindowMenuBarExtraStyle { .init() }
}

@available(macOS 13.0, *)
extension Scene {
    /// O estilo dos MenuBarExtra da cena (o mOS não cria o item de status).
    public func menuBarExtraStyle<S>(_ style: S) -> some Scene where S: MenuBarExtraStyle { self }
}

// MARK: - GroupBoxStyle

@available(macOS 11.0, *)
public protocol GroupBoxStyle {
    associatedtype Body: View
    @ViewBuilder func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = GroupBoxStyleConfiguration
}

@available(macOS 11.0, *)
public struct DefaultGroupBoxStyle: GroupBoxStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View {
        _MOSGroupBoxBody(label: configuration.label, content: configuration.content)
    }
}

@available(macOS 11.0, *)
extension GroupBoxStyle where Self == DefaultGroupBoxStyle {
    public static var automatic: DefaultGroupBoxStyle { .init() }
}

private struct MOSGroupBoxStyleKey: EnvironmentKey {
    static var defaultValue: (any GroupBoxStyle)? { nil }
}

extension EnvironmentValues {
    var _mosGroupBoxStyle: (any GroupBoxStyle)? {
        get { self[MOSGroupBoxStyleKey.self] }
        set { self[MOSGroupBoxStyleKey.self] = newValue }
    }
}

@available(macOS 11.0, *)
extension View {
    /// O estilo dos GroupBox de dentro.
    public func groupBoxStyle<S>(_ style: S) -> some View where S: GroupBoxStyle {
        environment(\._mosGroupBoxStyle, style)
    }
}

func _mosGroupBoxStyleBody<S: GroupBoxStyle>(_ style: S, _ configuration: GroupBoxStyleConfiguration) -> AnyView {
    AnyView(style.makeBody(configuration: configuration))
}

// MARK: - Gesture.modifiers

@available(macOS 10.15, *)
public struct _ModifiersGesture<Content>: Gesture where Content: Gesture {
    public typealias Value = Content.Value
    var content: Content
    var modifiers: EventModifiers

    public var body: Content { content }
}

@available(macOS 10.15, *)
extension Gesture {
    /// Só reconhece o gesto com as teclas modificadoras dadas (o mOS não confere as teclas).
    public func modifiers(_ modifiers: EventModifiers) -> _ModifiersGesture<Self> {
        _ModifiersGesture(content: self, modifiers: modifiers)
    }
}

// MARK: - layout, navegação, popover e alerta

// A proposta do pai imediato pode ser indefinida (ScrollView) ou já
// dividida (HStack). A medida vem do contêiner mais próximo pelo ambiente.
private struct MOSContainerSizeKey: EnvironmentKey {
    static var defaultValue: CGSize? { nil }
}

extension EnvironmentValues {
    var _mosContainerSize: CGSize? {
        get { self[MOSContainerSizeKey.self] }
        set { self[MOSContainerSizeKey.self] = newValue }
    }
}

private struct MOSRelativeFrame: ViewModifier {
    var axes: Axis.Set
    var alignment: Alignment
    var length: (CGFloat, Axis) -> CGFloat
    @Environment(\._mosContainerSize) private var size

    func body(content: Content) -> some View {
        if let size {
            content.frame(width: axes.contains(.horizontal) ? max(0, length(size.width, .horizontal)) : nil,
                          height: axes.contains(.vertical) ? max(0, length(size.height, .vertical)) : nil,
                          alignment: alignment)
        } else {
            content.frame(maxWidth: axes.contains(.horizontal) ? .infinity : nil,
                          maxHeight: axes.contains(.vertical) ? .infinity : nil, alignment: alignment)
        }
    }
}

@available(macOS 14.0, *)
extension View {
    public func containerRelativeFrame(_ axes: Axis.Set, alignment: Alignment = .center) -> some View {
        containerRelativeFrame(axes, alignment: alignment) { tamanho, _ in tamanho }
    }

    public func containerRelativeFrame(_ axes: Axis.Set, count: Int, span: Int = 1, spacing: CGFloat,
                                       alignment: Alignment = .center) -> some View {
        containerRelativeFrame(axes, alignment: alignment) { tamanho, _ in
            guard count > 0, span > 0 else { return 0 }
            let coluna = (tamanho - CGFloat(count - 1) * spacing) / CGFloat(count)
            return CGFloat(span) * coluna + CGFloat(span - 1) * spacing
        }
    }

    public func containerRelativeFrame(_ axes: Axis.Set, alignment: Alignment = .center,
                                       _ length: @escaping (CGFloat, Axis) -> CGFloat) -> some View {
        modifier(MOSRelativeFrame(axes: axes, alignment: alignment, length: length))
    }
}

@available(macOS 13.0, *)
extension View {
    /// Esconde o botão de voltar da barra de navegação (o mOS não desenha esse botão no macOS).
    public func navigationBarBackButtonHidden(_ hidesBackButton: Bool = true) -> some View { self }
}

/// O selo de uma linha: o texto vai à direita, como nas listas do macOS. O destaque (badgeProminence) muda a cor.
private struct _MOSBadge: ViewModifier {
    var rotulo: Text?
    @Environment(\.badgeProminence) private var destaque

    func body(content: Content) -> some View {
        if let rotulo {
            HStack(spacing: 6) {
                content
                Spacer(minLength: 4)
                rotulo.font(.callout).monospacedDigit()
                    .foregroundColor(destaque._mosNivel > 0 ? .white : (destaque._mosNivel < 0 ? Color.secondary.opacity(0.6) : .secondary))
                    .padding(.horizontal, destaque._mosNivel > 0 ? 6 : 0)
                    .background(Capsule().fill(destaque._mosNivel > 0 ? Color.red : Color.clear))
            }
        } else {
            content
        }
    }
}

@available(macOS 12.0, *)
extension View {
    /// A contagem de uma linha de lista; zero não mostra nada, como na Apple.
    public func badge(_ count: Int) -> some View {
        modifier(_MOSBadge(rotulo: count == 0 ? nil : Text(verbatim: "\(count)")))
    }
    public func badge(_ label: Text?) -> some View { modifier(_MOSBadge(rotulo: label)) }
    public func badge(_ key: LocalizedStringKey?) -> some View { modifier(_MOSBadge(rotulo: key.map { Text($0) })) }
    @_disfavoredOverload
    public func badge<S>(_ label: S?) -> some View where S: StringProtocol { modifier(_MOSBadge(rotulo: label.map { Text($0) })) }
}

/// As formas antigas (rótulo não opcional), que os apps compilados com SDKs anteriores chamam.
@available(macOS 12.0, *)
extension View {
    @usableFromInline
    func badge(_ key: LocalizedStringKey) -> some View { badge(Optional(key)) }
    @usableFromInline
    func badge<S>(_ label: S) -> some View where S: StringProtocol { badge(Optional(label)) }
}

@available(macOS 10.15, *)
extension View {
    /// Um popover enquanto `item` não é nil.
    public func popover<Item, Content>(item: Binding<Item?>, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds),
                                       arrowEdge: Edge? = nil,
                                       @ViewBuilder content: @escaping (Item) -> Content) -> some View
        where Item: Identifiable, Content: View {
        let shown = Binding<Bool>(get: { item.wrappedValue != nil },
                                  set: { if !$0 { item.wrappedValue = nil } })
        return popover(isPresented: shown, attachmentAnchor: attachmentAnchor, arrowEdge: arrowEdge ?? .top) {
            if let value = item.wrappedValue { content(value) }
        }
    }

    /// A forma antiga (arrowEdge não opcional), que os apps compilados com SDKs anteriores chamam; como na Apple,
    /// fica @usableFromInline interna para não brigar com a nova na resolução de sobrecarga.
    @usableFromInline
    func popover<Item, Content>(item: Binding<Item?>, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds),
                                arrowEdge: Edge, @ViewBuilder content: @escaping (Item) -> Content) -> some View
        where Item: Identifiable, Content: View {
        popover(item: item, attachmentAnchor: attachmentAnchor, arrowEdge: Optional(arrowEdge), content: content)
    }
}

@available(macOS 12.0, *)
extension View {
    public func alert<A, M, T>(_ titleKey: LocalizedStringKey, isPresented: Binding<Bool>, presenting data: T?,
                               @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View
        where A: View, M: View {
        alert(Text(titleKey), isPresented: isPresented, presenting: data, actions: actions, message: message)
    }
}

// MARK: - acessibilidade (sem leitor de tela no mOS: a view fica como é)

@available(macOS 10.15, *)
extension View {
    @_disfavoredOverload
    public func accessibilityInputLabels<S>(_ inputLabels: [S]) -> ModifiedContent<Self, AccessibilityAttachmentModifier>
        where S: StringProtocol {
        accessibilityHidden(false)
    }

    public func accessibilityRespondsToUserInteraction(_ respondsToUserInteraction: Bool = true)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityHidden(false)
    }

    public func accessibilityScrollAction(_ handler: @escaping (Edge) -> Void)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityHidden(false)
    }
}

@available(macOS 10.15, *)
extension ModifiedContent where Modifier == AccessibilityAttachmentModifier {
    public func accessibilitySortPriority(_ sortPriority: Double) -> ModifiedContent<Content, Modifier> {
        update(AccessibilityProperties.SortPriorityKey.self, replacing: sortPriority)
    }

    @_disfavoredOverload
    public func accessibilityInputLabels<S>(_ inputLabels: [S]) -> ModifiedContent<Content, Modifier> where S: StringProtocol {
        self
    }

    public func accessibilityRespondsToUserInteraction(_ respondsToUserInteraction: Bool = true)
        -> ModifiedContent<Content, Modifier> { self }

    @available(macOS, deprecated: 100000.0, renamed: "accessibilityHidden(_:)")
    public func accessibility(hidden: Bool) -> ModifiedContent<Content, Modifier> { accessibilityHidden(hidden) }
}
#endif
