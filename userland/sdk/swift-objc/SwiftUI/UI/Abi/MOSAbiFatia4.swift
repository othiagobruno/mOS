// mOS — ABI da fatia 4 (módulo SwiftUI): tipos e membros do SwiftUI da Apple que o mOS não exportava. As assinaturas
// seguem o swiftinterface do MacOSX.sdk, para o app compilado com o SDK real achar o símbolo; os corpos são do mOS.
// Membros que a Apple marca como indisponíveis no macOS existem no binário dela (o app de catálogo pode ligar neles)
// e aqui ficam disponíveis, com o comportamento mais próximo que o mOS tem.
public import Foundation
public import OpenSwiftUICore

// MARK: - prioridade de visibilidade dos itens do toolbar

/// Ordem em que os itens do toolbar somem quando falta espaço: a maior prioridade fica por último.
@available(macOS 26.1, *)
public struct ToolbarItemVisibilityPriority: Hashable, Sendable {
    /// posição na escala (0 é o automático)
    let nivel: Int

    public static var automatic: ToolbarItemVisibilityPriority { .init(nivel: 0) }
    public static var low: ToolbarItemVisibilityPriority { .init(nivel: -100) }
    public static var high: ToolbarItemVisibilityPriority { .init(nivel: 100) }

    init(nivel: Int) { self.nivel = nivel }
    public init(lowerThan other: ToolbarItemVisibilityPriority) { nivel = other.nivel - 1 }
    public init(higherThan other: ToolbarItemVisibilityPriority) { nivel = other.nivel + 1 }

    /// a prioridade deslocada de `by` degraus
    public func adjusted(by delta: Int) -> ToolbarItemVisibilityPriority { .init(nivel: nivel + delta) }

    public static func == (a: ToolbarItemVisibilityPriority, b: ToolbarItemVisibilityPriority) -> Bool { a.nivel == b.nivel }
    public func hash(into hasher: inout Hasher) { hasher.combine(nivel) }
}

@available(macOS 26.1, *)
extension ToolbarItemVisibilityPriority: Comparable {
    public static func < (a: ToolbarItemVisibilityPriority, b: ToolbarItemVisibilityPriority) -> Bool { a.nivel < b.nivel }
}

// MARK: - compressão vertical do toolbar

/// O que o toolbar sacrifica primeiro quando a altura aperta (no mOS a barra tem altura fixa: só guarda a escolha).
@available(macOS 27.1, *)
public struct ToolbarVerticalCompressionBehavior: Hashable, Sendable {
    let tipo: Int
    public static var automatic: ToolbarVerticalCompressionBehavior { .init(tipo: 0) }
    public static var prefersToolbarItems: ToolbarVerticalCompressionBehavior { .init(tipo: 1) }
    public static var prefersTabBar: ToolbarVerticalCompressionBehavior { .init(tipo: 2) }
    public static func == (a: ToolbarVerticalCompressionBehavior, b: ToolbarVerticalCompressionBehavior) -> Bool { a.tipo == b.tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(tipo) }
}

// MARK: - estilo dos rótulos do toolbar

/// Como os rótulos dos itens do toolbar aparecem.
@available(macOS 15.0, *)
public struct ToolbarLabelStyle: Sendable, Equatable {
    enum Tipo: Int, Sendable { case automatico, tituloEIcone, soIcone, soTitulo }
    let tipo: Tipo
    public static var automatic: ToolbarLabelStyle { .init(tipo: .automatico) }
    public static var titleAndIcon: ToolbarLabelStyle { .init(tipo: .tituloEIcone) }
    public static var iconOnly: ToolbarLabelStyle { .init(tipo: .soIcone) }
    public static var titleOnly: ToolbarLabelStyle { .init(tipo: .soTitulo) }
    public static func == (a: ToolbarLabelStyle, b: ToolbarLabelStyle) -> Bool { a.tipo == b.tipo }
}

// MARK: - tipo de entrada da rolagem

/// A origem de um gesto de rolagem.
@available(macOS 15.0, *)
public struct ScrollInputKind: Sendable, Equatable {
    let tipo: Int
    let eixos: Axis.Set
    public static let handGestureShortcut = ScrollInputKind(tipo: 1, eixos: [])
    public static let indirectTouch = ScrollInputKind(tipo: 2, eixos: [])
    public static func look(axes: Axis.Set) -> ScrollInputKind { .init(tipo: 3, eixos: axes) }
    public static let look = ScrollInputKind(tipo: 3, eixos: [.horizontal, .vertical])
    public static func == (a: ScrollInputKind, b: ScrollInputKind) -> Bool { a.tipo == b.tipo && a.eixos == b.eixos }
}

// MARK: - acessório inferior da TabView

@available(macOS 26.0, *)
public enum TabViewBottomAccessoryPlacement: Hashable, Sendable {
    case inline
    case expanded
}

// MARK: - personalização das abas

/// Se o usuário pode reordenar ou esconder uma aba (no macOS só o automático tem efeito).
@available(macOS 15.0, *)
public struct TabCustomizationBehavior: Equatable {
    let tipo: Int
    public static var automatic: TabCustomizationBehavior { .init(tipo: 0) }
    public static var reorderable: TabCustomizationBehavior { .init(tipo: 1) }
    public static var disabled: TabCustomizationBehavior { .init(tipo: 2) }
    public static func == (a: TabCustomizationBehavior, b: TabCustomizationBehavior) -> Bool { a.tipo == b.tipo }
}

// MARK: - opções do navegador de arquivos dos diálogos

@available(macOS 14.0, *)
public struct FileDialogBrowserOptions: OptionSet {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    /// mostra o conteúdo dos pacotes (.app, .bundle) como pastas
    public static let enumeratePackages = FileDialogBrowserOptions(rawValue: 1 << 0)
    /// mostra os arquivos ocultos
    public static let includeHiddenFiles = FileDialogBrowserOptions(rawValue: 1 << 1)
    /// mostra as extensões dos nomes
    public static let displayFileExtensions = FileDialogBrowserOptions(rawValue: 1 << 2)
}

// MARK: - colocações de toolbar de outras plataformas

// No mOS a barra tem três regiões (navegação à esquerda, principal no centro, o resto à direita): cada colocação de
// iOS/visionOS cai na região equivalente.
@available(macOS 11.0, *)
extension ToolbarItemPlacement {
    public static var topBarLeading: ToolbarItemPlacement { .navigation }
    public static var topBarTrailing: ToolbarItemPlacement { .primaryAction }
    public static var topBarPinnedTrailing: ToolbarItemPlacement { .primaryAction }
    public static var navigationBarLeading: ToolbarItemPlacement { .navigation }
    public static var navigationBarTrailing: ToolbarItemPlacement { .primaryAction }
    public static var title: ToolbarItemPlacement { .principal }
    @usableFromInline
    internal static var _title: ToolbarItemPlacement { .principal }
    public static var largeTitle: ToolbarItemPlacement { .principal }
    public static var subtitle: ToolbarItemPlacement { .principal }
    public static var largeSubtitle: ToolbarItemPlacement { .principal }
    public static var bottomBar: ToolbarItemPlacement { .status }
    public static var bottomOrnament: ToolbarItemPlacement { .status }

    /// a barra de acessórios da janela: no mOS os itens dela vão para a região secundária
    @available(macOS 13.0, *)
    public static func accessoryBar<ID>(id: ID) -> ToolbarItemPlacement where ID: Hashable { .secondaryAction }

    /// a colocação de uma barra de acessórios identificada (o corpo inlinável de accessoryBar(id:) chama este init)
    @usableFromInline
    internal init<ID>(id: ID) where ID: Hashable { self = .secondaryAction }

    @available(macOS 14.0, *)
    @usableFromInline
    internal static func backDeployable_accessoryBar<ID>(id: ID) -> ToolbarItemPlacement where ID: Hashable {
        accessoryBar(id: id)
    }
}

// MARK: - colocações do campo de busca

@available(macOS 12.0, *)
extension SearchFieldPlacement {
    /// a gaveta da barra de navegação do iOS: no mOS, o campo vai para o toolbar
    public static var navigationBarDrawer: SearchFieldPlacement { .toolbar }
    public static func navigationBarDrawer(displayMode: NavigationBarDrawerDisplayMode) -> SearchFieldPlacement { .toolbar }

    /// quando a gaveta aparece
    public struct NavigationBarDrawerDisplayMode: Sendable {
        let sempre: Bool
        public static let automatic = NavigationBarDrawerDisplayMode(sempre: false)
        public static let always = NavigationBarDrawerDisplayMode(sempre: true)
    }
}

// MARK: - tamanho ideal da janela

/// O que o botão de zoom da janela usa como tamanho ideal.
@available(macOS 15.0, *)
public struct WindowIdealSize: Sendable {
    let tipo: Int
    public static let automatic = WindowIdealSize(tipo: 0)
    public static let fitToContent = WindowIdealSize(tipo: 1)
    public static let maximum = WindowIdealSize(tipo: 2)
}

// MARK: - estilos de abas

/// Abas agrupadas (no mOS o TabView tem um desenho só, a barra de abas no alto; o estilo não monta views).
@available(macOS 15.0, *)
public struct GroupedTabViewStyle: TabViewStyle {
    nonisolated public init() {}
    nonisolated public static func _makeView<SelectionValue>(value: _GraphValue<_TabViewValue<GroupedTabViewStyle, SelectionValue>>,
                                                           inputs: _ViewInputs) -> _ViewOutputs where SelectionValue: Hashable {
        _ViewOutputs()
    }
    nonisolated public static func _makeViewList<SelectionValue>(value: _GraphValue<_TabViewValue<GroupedTabViewStyle, SelectionValue>>,
                                                               inputs: _ViewListInputs) -> _ViewListOutputs where SelectionValue: Hashable {
        _ViewListOutputs.emptyViewList(inputs: inputs)
    }
}

/// Abas que viram barra lateral quando há espaço (no mOS, a mesma barra de abas).
@available(macOS 15.0, *)
public struct SidebarAdaptableTabViewStyle: TabViewStyle {
    nonisolated public init() {}
    nonisolated public static func _makeView<SelectionValue>(value: _GraphValue<_TabViewValue<SidebarAdaptableTabViewStyle, SelectionValue>>,
                                                           inputs: _ViewInputs) -> _ViewOutputs where SelectionValue: Hashable {
        _ViewOutputs()
    }
    nonisolated public static func _makeViewList<SelectionValue>(value: _GraphValue<_TabViewValue<SidebarAdaptableTabViewStyle, SelectionValue>>,
                                                               inputs: _ViewListInputs) -> _ViewListOutputs where SelectionValue: Hashable {
        _ViewListOutputs.emptyViewList(inputs: inputs)
    }
}

@available(macOS 15.0, *)
extension TabViewStyle where Self == GroupedTabViewStyle {
    public static var grouped: GroupedTabViewStyle { .init() }
}

@available(macOS 15.0, *)
extension TabViewStyle where Self == SidebarAdaptableTabViewStyle {
    public static var sidebarAdaptable: SidebarAdaptableTabViewStyle { .init() }
}

// MARK: - outros estilos

/// O seletor de data em rodas do iOS: no mOS, o mesmo campo de data dos outros estilos.
@available(macOS 10.15, *)
public struct WheelDatePickerStyle: DatePickerStyle {
    public init() {}
    public func makeBody(configuration: WheelDatePickerStyle.Configuration) -> some View {
        DefaultDatePickerStyle().makeBody(configuration: configuration)
    }
}

/// Lista em carrossel do watchOS: no mOS, a lista comum.
@available(macOS 10.15, *)
public struct CarouselListStyle: ListStyle {
    public init() {}
    public var _mosInfo: _MOSListStyleInfo { DefaultListStyle()._mosInfo }
}

/// Seletor em abas: no mOS, o segmentado (o desenho mais próximo de uma fileira de abas).
@available(macOS 10.15, *)
public struct TabsPickerStyle: PickerStyle {
    public init() {}
    public var _mosKind: _MOSPickerKind { .segmented }
}

// MARK: - MenuButton (o botão de menu antigo do macOS)

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `Menu` instead.")
public struct MenuButton<Label, Content>: View where Label: View, Content: View {
    let rotulo: Label
    let conteudo: Content

    nonisolated public init(label: Label, @ViewBuilder content: () -> Content) {
        rotulo = label
        conteudo = content()
    }

    nonisolated public var body: some View {
        MainActor.assumeIsolated { Menu(content: { conteudo }, label: { rotulo }) }
    }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Use `Menu` instead.")
extension MenuButton where Label == Text {
    nonisolated public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: () -> Content) {
        self.init(label: Text(titleKey), content: content)
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(label: Text(title), content: content)
    }
}

// MARK: - conteúdo de "sem resultados" da busca

/// As partes do ContentUnavailableView.search: o rótulo com a lupa, a dica e as ações (nenhuma).
@available(macOS 14.0, *)
public struct SearchUnavailableContent {
    public struct Label: View {
        nonisolated public var body: some View {
            MainActor.assumeIsolated { OpenSwiftUI.Label("Sem resultados", systemImage: "magnifyingglass") }
        }
    }

    public struct Description: View {
        nonisolated public var body: some View {
            MainActor.assumeIsolated { Text("Confira a ortografia ou tente outra busca.") }
        }
    }

    public struct Actions: View {
        nonisolated public var body: some View { EmptyView() }
    }
}

// MARK: - espaços imersivos

/// Abre um espaço imersivo (visionOS). O Mac não tem espaços imersivos: a ação responde `.error` sem abrir nada.
@available(macOS 14.0, *)
public struct OpenImmersiveSpaceAction: Sendable {
    public enum Result: Sendable {
        case opened
        case userCancelled
        case error
    }

    init() {}

    @discardableResult
    public func callAsFunction(id: String) async -> OpenImmersiveSpaceAction.Result { .error }

    @discardableResult
    public func callAsFunction<D>(value: D) async -> OpenImmersiveSpaceAction.Result where D: Decodable, D: Encodable, D: Hashable {
        .error
    }

    @discardableResult
    public func callAsFunction<D>(id: String, value: D) async -> OpenImmersiveSpaceAction.Result where D: Decodable, D: Encodable, D: Hashable {
        .error
    }
}

/// Fecha o espaço imersivo aberto: no Mac nunca há um, então não faz nada.
@available(macOS 14.0, *)
public struct DismissImmersiveSpaceAction {
    init() {}
    public func callAsFunction() async {}
}

// MARK: - valores do ambiente do módulo SwiftUI

private struct _MOSToolbarVerticalEdgeKey: EnvironmentKey { static let defaultValue: HorizontalEdge? = nil }
private struct _MOSSplitArrangementAxisKey: EnvironmentKey { static let defaultValue: Axis? = nil }
private struct _MOSOverlayArrangementZIndexKey: EnvironmentKey { static let defaultValue = 0 }
private struct _MOSReduceHighlightingEffectsKey: EnvironmentKey { static let defaultValue = false }

extension EnvironmentValues {
    /// A borda em que o toolbar vertical fica (o mOS só tem toolbar horizontal: nil, a não ser que o app escreva).
    @available(macOS 27.1, *)
    public var toolbarVerticalEdge: HorizontalEdge? {
        get { self[_MOSToolbarVerticalEdgeKey.self] }
        set { self[_MOSToolbarVerticalEdgeKey.self] = newValue }
    }

    /// O eixo do arranjo dividido em que a view está.
    @available(macOS 27.1, *)
    public var splitArrangementAxis: Axis? {
        get { self[_MOSSplitArrangementAxisKey.self] }
        set { self[_MOSSplitArrangementAxisKey.self] = newValue }
    }

    /// A ordem em z da view num arranjo sobreposto.
    @available(macOS 27.1, *)
    public var overlayArrangementZIndex: Int {
        get { self[_MOSOverlayArrangementZIndexKey.self] }
        set { self[_MOSOverlayArrangementZIndexKey.self] = newValue }
    }

    /// Se o usuário pediu menos efeitos de realce (o mOS não tem o ajuste: falso por padrão).
    public var accessibilityReduceHighlightingEffects: Bool {
        get { self[_MOSReduceHighlightingEffectsKey.self] }
        set { self[_MOSReduceHighlightingEffectsKey.self] = newValue }
    }

    /// Se as bordas dos botões aparecem: o mesmo ajuste de "mostrar formas dos botões".
    public var accessibilityShowBorders: Bool { _accessibilityShowButtonShapes }
}
