// mOS: lote 23 do SwiftUI. Tipos de barra de ferramentas, campos, botões e telas com o nome do SDK do macOS.
public import Foundation
public import OpenSwiftUICore

// MARK: - DisplayProxy

/// A tela onde a janela está: limites, margens seguras e a parte visível.
@available(macOS 15.0, *)
public struct DisplayProxy: Equatable {
    public let bounds: CGRect
    public let safeAreaInsets: EdgeInsets
    public let visibleRect: CGRect
}

// MARK: - indicador de revelação

/// A seta de "abre para dentro" das linhas de lista.
@available(macOS 10.15, *)
public struct _DisclosureIndicator: View {
    nonisolated public init() {}
    nonisolated public var body: some View {
        Image(systemName: "chevron.right").font(.system(size: 11, weight: .semibold)).foregroundStyle(.secondary)
    }
}

// MARK: - menu do título na barra

/// O menu do título da janela. Os itens vão para o mesmo lugar que o `toolbarTitleMenu(content:)` usa.
@available(macOS 13.0, *)
public struct ToolbarTitleMenu<Content>: ToolbarContent, CustomizableToolbarContent where Content: View {
    let conteudo: Content
    nonisolated public init() where Content == EmptyView { conteudo = EmptyView() }
    nonisolated public init(@ViewBuilder content: () -> Content) { conteudo = content() }
    public var body: Never { return Swift.fatalError() }
    public var _mosToolbarItems: [_MOSToolbarItem] { [] }
}

// MARK: - item padrão da barra

/// Um item padrão do sistema (mostrar a barra lateral, título) na colocação pedida. O mOS já põe esses itens.
@available(macOS 26.0, *)
public struct DefaultToolbarItem: ToolbarContent {
    let tipo: ToolbarDefaultItemKind
    let colocacao: ToolbarItemPlacement
    nonisolated public init(kind: ToolbarDefaultItemKind, placement: ToolbarItemPlacement = .automatic) {
        tipo = kind
        colocacao = placement
    }
    nonisolated public var body: some ToolbarContent { ToolbarItemGroup(placement: colocacao) { EmptyView() } }
}

// MARK: - comportamento de eixo de um item

@available(macOS 27.1, *)
public struct ToolbarItemAxisBehavior: Hashable, Sendable {
    internal let codigo: Int
    public static var automatic: ToolbarItemAxisBehavior { ToolbarItemAxisBehavior(codigo: 0) }
    @available(macOS, unavailable)
    public static var horizontalOnly: ToolbarItemAxisBehavior { ToolbarItemAxisBehavior(codigo: 1) }
    public static var verticalPreferred: ToolbarItemAxisBehavior { ToolbarItemAxisBehavior(codigo: 2) }
}

@available(macOS 27.1, *)
extension ToolbarContent {
    /// A barra do mOS é horizontal: o comportamento não muda nada.
    nonisolated public func axisBehavior(_ behavior: ToolbarItemAxisBehavior) -> some ToolbarContent { self }
}

@available(macOS 27.1, *)
extension CustomizableToolbarContent {
    nonisolated public func axisBehavior(_ behavior: ToolbarItemAxisBehavior) -> some CustomizableToolbarContent { self }
}

// MARK: - campo com borda (macOS 27)

@available(macOS 27.0, *)
public struct BorderedTextFieldStyle: TextFieldStyle {
    public init() {}
    public func _body(configuration: TextField<BorderedTextFieldStyle._Label>) -> some View {
        configuration._mosStyledField(plain: false)
    }
}

@available(macOS 27.0, *)
extension TextFieldStyle where Self == BorderedTextFieldStyle {
    public static var bordered: BorderedTextFieldStyle { .init() }
}

// MARK: - botão da barra de acessórios

/// O botão de ação de uma barra de acessórios (filtros de busca): texto sem moldura, realçado ao passar.
@available(macOS 14.0, *)
public struct AccessoryBarActionButtonStyle: PrimitiveButtonStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: AccessoryBarActionButtonStyle.Configuration) -> some View {
        MainActor.assumeIsolated {
            Button(action: { configuration.trigger() }) { configuration.label }
                .buttonStyle(.borderless)
                .padding(.horizontal, 6)
        }
    }
}

@available(macOS 14.0, *)
extension PrimitiveButtonStyle where Self == AccessoryBarActionButtonStyle {
    public static var accessoryBarAction: AccessoryBarActionButtonStyle { AccessoryBarActionButtonStyle() }
}

// MARK: - link de Ajustes padrão

@available(macOS 14.0, *)
public struct DefaultSettingsLinkLabel: View {
    nonisolated public var body: some View { Text("Ajustes…") }
}

@available(macOS 14.0, *)
extension SettingsLink where Label == DefaultSettingsLinkLabel {
    nonisolated public init() { self.init { DefaultSettingsLinkLabel() } }
}

// MARK: - botão de menu suspenso (antigo)

@available(macOS 10.15, *)
@MainActor @preconcurrency
public struct _PullDownButton<Label, Content>: View where Label: View, Content: View {
    let rotulo: Label
    let conteudo: Content
    public init(label: Label, @ViewBuilder content: () -> Content) {
        rotulo = label
        conteudo = content()
    }
    public var body: some View { Menu(content: { conteudo }, label: { rotulo }) }
}

@available(macOS, deprecated, introduced: 10.15, message: "Use MenuButton instead.")
extension _PullDownButton where Label == Text {
    public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: () -> Content) {
        self.init(label: Text(titleKey), content: content)
    }
    @_disfavoredOverload
    public init<S>(_ title: S, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(label: Text(title), content: content)
    }
}

// MARK: - rótulo do índice de seção

@available(macOS 15.0, *)
@usableFromInline
internal enum SectionIndexLabel {
    case text(Text)
    case image(Image)
}

@available(macOS 15.0, *)
@usableFromInline
internal struct SectionIndexLabelKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: SectionIndexLabel? { nil }
    @usableFromInline internal typealias Value = SectionIndexLabel?
}
