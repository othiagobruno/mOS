// Estilos de abas, de navegação, de editor de texto e de grupo de controles: os protocolos da Apple, os estilos
// prontos e os modificadores.
//
// O TabView e o NavigationView do mOS são views comuns (MOSContainers.swift, MOSNavigation.swift) e não passam pelo
// _makeView dos estilos. Os requisitos de grafo dos protocolos existem para as conformidades e nunca são chamados.
// O que muda de fato: StackNavigationViewStyle põe o NavigationView numa coluna só, PlainTextEditorStyle tira o
// fundo e a borda do TextEditor, e o ControlGroup desenha pelo estilo do ambiente.
public import Foundation
public import OpenSwiftUICore

// MARK: - TabViewStyle

/// O valor que um estilo de abas recebe para montar a view (só o tipo: o mOS não o usa).
@available(macOS 10.15, *)
public struct _TabViewValue<Style, SelectionValue> where Style: TabViewStyle, SelectionValue: Hashable {}

@available(macOS 10.15, *)
@preconcurrency @MainActor public protocol TabViewStyle {
    nonisolated static func _makeView<SelectionValue>(value: _GraphValue<_TabViewValue<Self, SelectionValue>>, inputs: _ViewInputs) -> _ViewOutputs
        where SelectionValue: Hashable
    nonisolated static func _makeViewList<SelectionValue>(value: _GraphValue<_TabViewValue<Self, SelectionValue>>, inputs: _ViewListInputs) -> _ViewListOutputs
        where SelectionValue: Hashable
}

@available(macOS 10.15, *)
extension TabViewStyle {
    nonisolated public static func _makeView<SelectionValue>(value: _GraphValue<_TabViewValue<Self, SelectionValue>>, inputs: _ViewInputs) -> _ViewOutputs
        where SelectionValue: Hashable { fatalError("TabViewStyle._makeView: o TabView do mOS não monta pelo estilo") }
    nonisolated public static func _makeViewList<SelectionValue>(value: _GraphValue<_TabViewValue<Self, SelectionValue>>, inputs: _ViewListInputs) -> _ViewListOutputs
        where SelectionValue: Hashable { fatalError("TabViewStyle._makeViewList: o TabView do mOS não monta pelo estilo") }
}

/// O estilo padrão das abas.
@available(macOS 10.15, *)
public struct DefaultTabViewStyle: TabViewStyle {
    nonisolated public init() {}
}

/// Só a barra de abas, sem a barra lateral adaptável.
@available(macOS 15.0, *)
public struct TabBarOnlyTabViewStyle: TabViewStyle {
    nonisolated public init() {}
}

@available(macOS 10.15, *)
extension TabViewStyle where Self == DefaultTabViewStyle {
    public static var automatic: DefaultTabViewStyle { .init() }
}

@available(macOS 15.0, *)
extension TabViewStyle where Self == TabBarOnlyTabViewStyle {
    public static var tabBarOnly: TabBarOnlyTabViewStyle { .init() }
}

@available(macOS 10.15, *)
extension View {
    /// O estilo das abas de dentro. O TabView do mOS tem um desenho só, a barra de abas no alto.
    nonisolated public func tabViewStyle<S>(_ style: S) -> some View where S: TabViewStyle { self }
}

// MARK: - NavigationViewStyle

@available(macOS 10.15, *)
public struct _NavigationViewStyleConfiguration {
    @MainActor @preconcurrency public struct Content: View {
        let vista: AnyView
        public var body: some View { vista }
    }
    public let content: _NavigationViewStyleConfiguration.Content
}

@available(macOS 10.15, *)
public protocol NavigationViewStyle {
    associatedtype _Body: View
    @ViewBuilder func _body(configuration: _NavigationViewStyleConfiguration) -> Self._Body
    associatedtype _Body2: View = EmptyView
    @ViewBuilder func _columnBasedBody(configuration: _NavigationViewStyleConfiguration) -> Self._Body2
}

@available(macOS 10.15, *)
extension NavigationViewStyle where _Body2 == EmptyView {
    public func _columnBasedBody(configuration: _NavigationViewStyleConfiguration) -> EmptyView { EmptyView() }
}

/// Uma coluna só: cada destino empilha sobre o anterior.
@available(macOS 10.15, *)
public struct StackNavigationViewStyle: NavigationViewStyle {
    public init() {}
    public func _body(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
    public func _columnBasedBody(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
}

/// Colunas lado a lado (o padrão do macOS).
@available(macOS 10.15, *)
public struct DoubleColumnNavigationViewStyle: NavigationViewStyle {
    public init() {}
    public func _body(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
    public func _columnBasedBody(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
}

/// O estilo padrão de navegação.
@available(macOS 10.15, *)
public struct DefaultNavigationViewStyle: NavigationViewStyle {
    public init() {}
    public func _body(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
    public func _columnBasedBody(configuration: _NavigationViewStyleConfiguration) -> some View { configuration.content }
}

@available(macOS 10.15, *)
extension NavigationViewStyle where Self == StackNavigationViewStyle {
    public static var stack: StackNavigationViewStyle { .init() }
}

@available(macOS 10.15, *)
extension NavigationViewStyle where Self == DoubleColumnNavigationViewStyle {
    public static var columns: DoubleColumnNavigationViewStyle { .init() }
}

@available(macOS 10.15, *)
extension NavigationViewStyle where Self == DefaultNavigationViewStyle {
    public static var automatic: DefaultNavigationViewStyle { .init() }
}

private struct _MOSNavigationStackKey: EnvironmentKey {
    static var defaultValue: Bool { false }
}

extension EnvironmentValues {
    /// navigationViewStyle(.stack): o NavigationView fica numa coluna só
    var _mosNavigationEmPilha: Bool {
        get { self[_MOSNavigationStackKey.self] }
        set { self[_MOSNavigationStackKey.self] = newValue }
    }
}

@available(macOS 10.15, *)
extension View {
    nonisolated public func navigationViewStyle<S>(_ style: S) -> some View where S: NavigationViewStyle {
        environment(\._mosNavigationEmPilha, style is StackNavigationViewStyle)
    }
}

// MARK: - TextEditorStyle

@available(macOS 14.0, *)
public struct TextEditorStyleConfiguration {}

@available(macOS 14.0, *)
@preconcurrency @MainActor public protocol TextEditorStyle {
    associatedtype Body: View
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = TextEditorStyleConfiguration
}

/// O editor com fundo e borda, como o padrão do macOS.
@available(macOS 14.0, *)
@MainActor @preconcurrency public struct AutomaticTextEditorStyle: TextEditorStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: Configuration) -> Body { Body() }
    @MainActor @preconcurrency public struct Body: View {
        @MainActor @preconcurrency public var body: some View { EmptyView() }
    }
}

/// O editor sem fundo nem borda.
@available(macOS 14.0, *)
public struct PlainTextEditorStyle: TextEditorStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: Configuration) -> some View { EmptyView() }
}

@available(macOS 14.0, *)
extension TextEditorStyle where Self == AutomaticTextEditorStyle {
    public static var automatic: AutomaticTextEditorStyle { .init() }
}

@available(macOS 14.0, *)
extension TextEditorStyle where Self == PlainTextEditorStyle {
    public static var plain: PlainTextEditorStyle { .init() }
}

private struct _MOSTextEditorPlainKey: EnvironmentKey {
    static var defaultValue: Bool { false }
}

extension EnvironmentValues {
    /// textEditorStyle(.plain): o TextEditor sem fundo nem borda
    var _mosTextEditorSimples: Bool {
        get { self[_MOSTextEditorPlainKey.self] }
        set { self[_MOSTextEditorPlainKey.self] = newValue }
    }
}

@available(macOS 14.0, *)
extension View {
    nonisolated public func textEditorStyle(_ style: some TextEditorStyle) -> some View {
        environment(\._mosTextEditorSimples, style is PlainTextEditorStyle)
    }
}

// MARK: - ControlGroupStyle

@available(macOS 12.0, *)
public struct ControlGroupStyleConfiguration {
    @MainActor @preconcurrency public struct Content: View {
        let vista: AnyView
        public var body: some View { vista }
    }
    public let content: ControlGroupStyleConfiguration.Content
    @MainActor @preconcurrency public struct Label: View {
        let vista: AnyView
        public var body: some View { vista }
    }
    public let label: ControlGroupStyleConfiguration.Label
}

@available(macOS 12.0, *)
@preconcurrency @MainActor public protocol ControlGroupStyle {
    associatedtype Body: View
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = ControlGroupStyleConfiguration
}

/// Os controles juntos numa moldura arredondada, como no macOS.
@available(macOS 12.0, *)
public struct AutomaticControlGroupStyle: ControlGroupStyle {
    @usableFromInline nonisolated init() {}
    nonisolated public func makeBody(configuration: Configuration) -> some View {
        HStack(spacing: 0) { configuration.content }
            .padding(.horizontal, 4)
            .overlay(RoundedRectangle(cornerRadius: 5).stroke(Color.gray.opacity(0.5), lineWidth: 1))
    }
}

/// Os botões de voltar e avançar da barra de ferramentas: lado a lado, sem moldura.
@available(macOS 13.0, *)
public struct NavigationControlGroupStyle: ControlGroupStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: Configuration) -> some View {
        HStack(spacing: 2) { configuration.content }
    }
}

@available(macOS 12.0, *)
extension ControlGroupStyle where Self == AutomaticControlGroupStyle {
    public static var automatic: AutomaticControlGroupStyle { .init() }
}

@available(macOS 13.0, *)
extension ControlGroupStyle where Self == NavigationControlGroupStyle {
    public static var navigation: NavigationControlGroupStyle { .init() }
}

private struct _MOSControlGroupStyleKey: EnvironmentKey {
    static var defaultValue: ((ControlGroupStyleConfiguration) -> AnyView)? { nil }
}

extension EnvironmentValues {
    /// o estilo do ControlGroup de dentro (nil: o automático)
    var _mosControlGroupStyle: ((ControlGroupStyleConfiguration) -> AnyView)? {
        get { self[_MOSControlGroupStyleKey.self] }
        set { self[_MOSControlGroupStyleKey.self] = newValue }
    }
}

@available(macOS 12.0, *)
extension View {
    nonisolated public func controlGroupStyle<S>(_ style: S) -> some View where S: ControlGroupStyle {
        environment(\._mosControlGroupStyle, { c in MainActor.assumeIsolated { AnyView(style.makeBody(configuration: c)) } })
    }
}

/// Monta a configuração e desenha pelo estilo do ambiente (usado pelo ControlGroup).
struct _MOSControlGroupCorpo: View {
    var conteudo: AnyView
    var rotulo: AnyView
    @Environment(\._mosControlGroupStyle) private var estilo

    var body: some View {
        let c = ControlGroupStyleConfiguration(content: .init(vista: conteudo), label: .init(vista: rotulo))
        if let estilo { estilo(c) } else { AutomaticControlGroupStyle().makeBody(configuration: c) }
    }
}
