// mOS — cenas, estilos de janela e comandos do macOS que o upstream OpenSwiftUI não declara, com as assinaturas da
// Apple: Window (janela única, aberta como o WindowGroup), Settings (não abre janela no início, como no macOS),
// CommandMenu e os grupos de comandos prontos (SidebarCommands...), windowStyle/windowToolbarStyle e os estilos,
// openSettings e os modificadores de cena do macOS 13/15.
//
// Stubs honestos: o mOS abre só a primeira cena com janela (UI/MOSApp.swift), então Settings nunca vira janela e
// openSettings não faz nada; os comandos não entram no menu (ver Replace/OpenSwiftUI/App/Commands/CommandGroup.swift);
// windowStyle e windowToolbarStyle não mudam a janela (a barra de título do AppKit do mOS é fixa).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import Foundation

// MARK: - Window

/// Uma cena de janela única com identificador.
@available(macOS 13.0, *)
public struct Window<Content>: Scene where Content: View {
    var title: Text
    var id: String
    var content: Content

    public init(_ title: Text, id: String, @ViewBuilder content: () -> Content) {
        self.title = title
        self.id = id
        self.content = content()
    }

    public init(_ titleKey: LocalizedStringKey, id: String, @ViewBuilder content: () -> Content) {
        self.init(Text(titleKey), id: id, content: content)
    }

    @_disfavoredOverload
    public init<S>(_ title: S, id: String, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(Text(title), id: id, content: content)
    }

    public var body: some Scene {
        WindowSceneList(
            configuration: WindowSceneConfiguration(
                attributes: WindowGroupConfigurationAttributes(),
                mainContent: AnyView(content),
                title: title,
                presentationDataType: nil,
                decoder: nil
            ),
            id: id,
            contentType: Content.self
        )
    }
}

// MARK: - Settings

/// A cena da janela de Ajustes do app. Como no macOS, não abre janela no início; no mOS ela também não abre pelo
/// menu (não há segunda janela de cena): o conteúdo fica guardado.
@available(macOS 11.0, *)
public struct Settings<Content>: Scene where Content: View {
    var content: Content

    public init(@ViewBuilder content: () -> Content) {
        self.content = content()
    }

    public var body: some Scene {
        _EmptyScene()
    }
}

// (OpenSettingsAction e EnvironmentValues.openSettings moram no módulo core: SwiftUI/Core/MOSCoreEnvironment.swift)

// MARK: - comandos

/// Um menu de comandos novo na barra de menus. No mOS os comandos não entram no menu (stub honesto).
@available(macOS 11.0, *)
public struct CommandMenu<Content>: Commands where Content: View {
    var name: Text
    var content: Content

    public init(_ name: Text, @ViewBuilder content: () -> Content) {
        self.name = name
        self.content = content()
    }

    public init(_ nameKey: LocalizedStringKey, @ViewBuilder content: () -> Content) {
        self.init(Text(nameKey), content: content)
    }

    @_disfavoredOverload
    public init<S>(_ name: S, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(Text(name), content: content)
    }

    /// `some Commands`, como no SDK. O grafo usa o _makeCommands abaixo, nunca o corpo.
    public var body: some Commands { EmptyCommands() }

    nonisolated public static func _makeCommands(content: _GraphValue<Self>, inputs: _CommandsInputs) -> _CommandsOutputs {
        _CommandsOutputs()
    }

    public func _resolve(into resolved: inout _ResolvedCommands) {}
}

/// Os grupos de comandos prontos do macOS. No mOS nenhum entra no menu.
@available(macOS 11.0, *)
public struct SidebarCommands: Commands {
    public init() {}
    public var body: some Commands { EmptyCommands() }
}

@available(macOS 11.0, *)
public struct ToolbarCommands: Commands {
    public init() {}
    public var body: some Commands { EmptyCommands() }
}

@available(macOS 11.0, *)
public struct TextEditingCommands: Commands {
    public init() {}
    public var body: some Commands { EmptyCommands() }
}

@available(macOS 11.0, *)
public struct TextFormattingCommands: Commands {
    public init() {}
    public var body: some Commands { EmptyCommands() }
}

@available(macOS 14.0, *)
public struct InspectorCommands: Commands {
    public init() {}
    public var body: some Commands { EmptyCommands() }
}

@available(macOS 11.0, *)
extension Scene {
    /// Tira os comandos padrão da cena. No mOS a cena não tem comandos de menu: sem efeito.
    @available(macOS 13.0, *)
    public func commandsRemoved() -> some Scene { self }
}

// MARK: - estilos de janela

/// Um estilo de janela. No mOS a barra de título do AppKit é fixa: os estilos não mudam a janela.
@available(macOS 11.0, *)
public protocol WindowStyle {}

@available(macOS 11.0, *)
public struct DefaultWindowStyle: WindowStyle { public init() {} }

@available(macOS 11.0, *)
public struct HiddenTitleBarWindowStyle: WindowStyle { public init() {} }

@available(macOS 11.0, *)
public struct TitleBarWindowStyle: WindowStyle { public init() {} }

@available(macOS 11.0, *)
extension WindowStyle where Self == DefaultWindowStyle {
    public static var automatic: DefaultWindowStyle { DefaultWindowStyle() }
}

@available(macOS 11.0, *)
extension WindowStyle where Self == HiddenTitleBarWindowStyle {
    public static var hiddenTitleBar: HiddenTitleBarWindowStyle { HiddenTitleBarWindowStyle() }
}

@available(macOS 11.0, *)
extension WindowStyle where Self == TitleBarWindowStyle {
    public static var titleBar: TitleBarWindowStyle { TitleBarWindowStyle() }
}

/// Um estilo de barra de ferramentas da janela (sem efeito no mOS).
@available(macOS 11.0, *)
public protocol WindowToolbarStyle {}

@available(macOS 11.0, *)
public struct DefaultWindowToolbarStyle: WindowToolbarStyle { public init() {} }

@available(macOS 11.0, *)
public struct UnifiedWindowToolbarStyle: WindowToolbarStyle {
    var showsTitle: Bool
    public init() { showsTitle = true }
    public init(showsTitle: Bool) { self.showsTitle = showsTitle }
}

@available(macOS 11.0, *)
public struct UnifiedCompactWindowToolbarStyle: WindowToolbarStyle {
    var showsTitle: Bool
    public init() { showsTitle = true }
    public init(showsTitle: Bool) { self.showsTitle = showsTitle }
}

@available(macOS 11.0, *)
public struct ExpandedWindowToolbarStyle: WindowToolbarStyle { public init() {} }

@available(macOS 11.0, *)
extension WindowToolbarStyle where Self == DefaultWindowToolbarStyle {
    public static var automatic: DefaultWindowToolbarStyle { DefaultWindowToolbarStyle() }
}

@available(macOS 11.0, *)
extension WindowToolbarStyle where Self == UnifiedWindowToolbarStyle {
    public static var unified: UnifiedWindowToolbarStyle { UnifiedWindowToolbarStyle() }
    public static func unified(showsTitle: Bool) -> UnifiedWindowToolbarStyle { UnifiedWindowToolbarStyle(showsTitle: showsTitle) }
}

@available(macOS 11.0, *)
extension WindowToolbarStyle where Self == UnifiedCompactWindowToolbarStyle {
    public static var unifiedCompact: UnifiedCompactWindowToolbarStyle { UnifiedCompactWindowToolbarStyle() }
    public static func unifiedCompact(showsTitle: Bool) -> UnifiedCompactWindowToolbarStyle {
        UnifiedCompactWindowToolbarStyle(showsTitle: showsTitle)
    }
}

@available(macOS 11.0, *)
extension WindowToolbarStyle where Self == ExpandedWindowToolbarStyle {
    public static var expanded: ExpandedWindowToolbarStyle { ExpandedWindowToolbarStyle() }
}

@available(macOS 11.0, *)
extension Scene {
    public func windowStyle<S>(_ style: S) -> some Scene where S: WindowStyle { self }

    public func windowToolbarStyle<S>(_ style: S) -> some Scene where S: WindowToolbarStyle { self }
}
#endif
