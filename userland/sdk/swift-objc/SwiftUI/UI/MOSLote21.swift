// mOS: lote 21 do SwiftUI. A família MenuButtonStyle do macOS 10.15 (só a ABI: o MenuButton do mOS desenha
// o Menu de hoje), os estilos de paleta e de menu do ControlGroup, o Picker em paleta, a navegação em colunas,
// o RenameButton e a TouchBar (o mOS não tem Touch Bar, então o conteúdo não aparece).
public import Foundation
public import OpenSwiftUICore

// MARK: - MenuButtonStyle (antigo)

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `MenuStyle` instead.")
public protocol MenuButtonStyle {
    associatedtype _Body: View
    @ViewBuilder func _body(configuration: Self._Configuration) -> Self._Body
    typealias _Configuration = _MenuButtonStyleConfiguration
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `MenuStyle.Configuration` instead.")
public struct _MenuButtonStyleConfiguration {
    @MainActor @preconcurrency public struct Label: View {
        let vista: AnyView
        public var body: some View { vista }
    }
    @MainActor @preconcurrency public struct Content: View {
        let vista: AnyView
        public var body: some View { vista }
    }
    public var label: _MenuButtonStyleConfiguration.Label
    public var content: _MenuButtonStyleConfiguration.Content
    public init() {
        label = Label(vista: AnyView(EmptyView()))
        content = Content(vista: AnyView(EmptyView()))
    }
}

private func _mosMenuAntigo(_ c: _MenuButtonStyleConfiguration) -> some View {
    MainActor.assumeIsolated { Menu(content: { c.content }, label: { c.label }) }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `menuStyle(.automatic)` instead.")
public struct DefaultMenuButtonStyle: MenuButtonStyle {
    public init() {}
    public func _body(configuration: DefaultMenuButtonStyle._Configuration) -> some View { _mosMenuAntigo(configuration) }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `BorderedButtonMenuStyle` instead.")
public struct PullDownMenuButtonStyle: MenuButtonStyle {
    public init()
    {}
    public func _body(configuration: PullDownMenuButtonStyle._Configuration) -> some View { _mosMenuAntigo(configuration) }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `BorderlessButtonMenuStyle` instead.")
public struct BorderlessButtonMenuButtonStyle: MenuButtonStyle {
    public init() {}
    public func _body(configuration: BorderlessButtonMenuButtonStyle._Configuration) -> some View { _mosMenuAntigo(configuration) }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `BorderlessButtonMenuStyle` instead.")
public struct BorderlessPullDownMenuButtonStyle: MenuButtonStyle {
    public init() {}
    public func _body(configuration: BorderlessPullDownMenuButtonStyle._Configuration) -> some View { _mosMenuAntigo(configuration) }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `BorderedButtonMenuStyle` instead.")
public struct _TexturedPullDownMenuButtonStyle: MenuButtonStyle {
    public init() {}
    public func _body(configuration: _TexturedPullDownMenuButtonStyle._Configuration) -> some View { _mosMenuAntigo(configuration) }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `menuStyle(_:)` instead.")
extension View {
    /// O MenuButton do mOS desenha o Menu de hoje com qualquer um dos estilos antigos.
    nonisolated public func menuButtonStyle<S>(_ style: S) -> some View where S: MenuButtonStyle { self }
}

// MARK: - ControlGroup em menu e em paleta

@available(macOS 13.3, *)
public struct MenuControlGroupStyle: ControlGroupStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: MenuControlGroupStyle.Configuration) -> some View {
        MainActor.assumeIsolated { Menu(content: { configuration.content }, label: { configuration.label }) }
    }
}

@available(macOS 13.3, *)
extension ControlGroupStyle where Self == MenuControlGroupStyle {
    nonisolated public static var menu: MenuControlGroupStyle { .init() }
}

@available(macOS 14.0, *)
public struct PaletteControlGroupStyle: ControlGroupStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: PaletteControlGroupStyle.Configuration) -> some View {
        HStack(spacing: 4) { configuration.content }
    }
}

/// O menu compacto do ControlGroup: no mOS é o mesmo menu do `.menu`.
@available(macOS 13.3, *)
public struct CompactMenuControlGroupStyle: ControlGroupStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: CompactMenuControlGroupStyle.Configuration) -> some View {
        MainActor.assumeIsolated { Menu(content: { configuration.content }, label: { configuration.label }) }
    }
}

@available(macOS 13.3, *)
extension ControlGroupStyle where Self == CompactMenuControlGroupStyle {
    nonisolated public static var compactMenu: CompactMenuControlGroupStyle { .init() }
}

@available(macOS 14.0, *)
extension ControlGroupStyle where Self == PaletteControlGroupStyle {
    public static var palette: PaletteControlGroupStyle { .init() }
}

// MARK: - Picker em paleta

/// No mOS a paleta desenha as opções lado a lado, como o segmentado.
@available(macOS 14.0, *)
public struct PalettePickerStyle: PickerStyle {
    public init() {}
    public var _mosKind: _MOSPickerKind { .segmented }
}

@available(macOS 14.0, *)
extension PickerStyle where Self == PalettePickerStyle {
    public static var palette: PalettePickerStyle { .init() }
}

// MARK: - NavigationView em colunas

@available(macOS, introduced: 12.0, deprecated: 100000.0, message: "replace styled NavigationView with NavigationSplitView")
public struct ColumnNavigationViewStyle: NavigationViewStyle {
    @usableFromInline internal init() {}
    public func _body(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
    public func _columnBasedBody(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
}

@available(macOS, introduced: 12.0, deprecated: 100000.0, message: "replace styled NavigationView with NavigationSplitView")
extension NavigationViewStyle where Self == ColumnNavigationViewStyle {
    public static var columns: ColumnNavigationViewStyle { .init() }
}

// MARK: - RenameButton

public typealias _MOSRotuloRenomear = Label<Text, Image>
typealias _MOSRotuloPadrao = Label

@available(macOS 13.0, *)
public struct RenameButton<Label>: View where Label: View {
    @Environment(\.rename) private var renomear
    let rotulo: Label

    nonisolated public init() where Label == _MOSRotuloRenomear {
        rotulo = _MOSRotuloPadrao("Renomear", systemImage: "pencil")
    }

    /// Chama a ação de renomear do ambiente (`renameAction(_:)` ou a do documento); sem ela o botão fica inativo.
    nonisolated public var body: some View {
        MainActor.assumeIsolated {
            Button(action: { renomear?() }) { rotulo }.disabled(renomear == nil)
        }
    }
}

// MARK: - TouchBar

@available(macOS 10.15, *)
public struct TouchBar<Content> where Content: View {
    internal let id: String?
    internal let conteudo: Content

    public init(@ViewBuilder content: () -> Content) {
        id = nil
        conteudo = content()
    }

    public init(id: String, @ViewBuilder content: () -> Content) {
        self.id = id
        conteudo = content()
    }
}

@available(macOS 10.15, *)
extension View {
    /// O mOS não tem Touch Bar: o conteúdo é guardado e não aparece.
    nonisolated public func touchBar<Content>(_ touchBar: TouchBar<Content>) -> some View where Content: View { self }
}
