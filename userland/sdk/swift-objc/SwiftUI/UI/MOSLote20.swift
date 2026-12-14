// mOS: lote 20 do SwiftUI. Tipos pequenos do SDK do macOS (comportamentos de barra, menu, paleta e aba) e os
// modificadores que os recebem, mais o WindowVisibilityToggle. O mOS guarda o valor pedido; o que não tem efeito
// visível aqui está anotado em cada caso.
public import Foundation
public import OpenSwiftUICore

// MARK: - comportamento vertical da barra (macOS 27.1)

@available(macOS 27.1, *)
public struct ToolbarVerticalBehavior: Hashable, Sendable {
    internal let codigo: Int
    public static var automatic: ToolbarVerticalBehavior { ToolbarVerticalBehavior(codigo: 0) }
    public static var disabled: ToolbarVerticalBehavior { ToolbarVerticalBehavior(codigo: 1) }
}

@available(macOS 27.1, *)
extension View {
    /// A barra do mOS não encolhe ao rolar: o comportamento pedido não muda nada.
    nonisolated public func toolbarVerticalBehavior(_ behavior: ToolbarVerticalBehavior) -> some View { self }
}

// MARK: - ativação da busca numa aba

@available(macOS 26.0, *)
public struct TabSearchActivation: Hashable, Sendable {
    internal let codigo: Int
    public static var automatic: TabSearchActivation { TabSearchActivation(codigo: 0) }
    public static var searchTabSelection: TabSearchActivation { TabSearchActivation(codigo: 1) }
}

@available(macOS 26.0, *)
extension View {
    nonisolated public func tabViewSearchActivation(_ activation: TabSearchActivation) -> some View { self }
}

// MARK: - menu: fechar ao escolher

@available(macOS 13.3, *)
public struct MenuActionDismissBehavior: Equatable {
    internal let codigo: Int
    public static var automatic: MenuActionDismissBehavior { MenuActionDismissBehavior(codigo: 0) }
    public static var enabled: MenuActionDismissBehavior { MenuActionDismissBehavior(codigo: 1) }
    @available(macOS, unavailable)
    public static var disabled: MenuActionDismissBehavior { MenuActionDismissBehavior(codigo: 2) }
}

@available(macOS 13.3, *)
extension View {
    /// No macOS o menu sempre fecha ao escolher um item (o `.disabled` não existe aqui).
    nonisolated public func menuActionDismissBehavior(_ behavior: MenuActionDismissBehavior) -> some View { self }
}

// MARK: - efeito de seleção de uma paleta

@available(macOS 14.0, *)
public struct PaletteSelectionEffect: Sendable, Equatable {
    internal let codigo: Int
    internal let variante: SymbolVariants?

    public static func == (lhs: PaletteSelectionEffect, rhs: PaletteSelectionEffect) -> Bool {
        lhs.codigo == rhs.codigo && lhs.variante == rhs.variante
    }
    public static var automatic: PaletteSelectionEffect { PaletteSelectionEffect(codigo: 0, variante: nil) }
    public static func symbolVariant(_ variant: SymbolVariants) -> PaletteSelectionEffect {
        PaletteSelectionEffect(codigo: 1, variante: variant)
    }
    public static var custom: PaletteSelectionEffect { PaletteSelectionEffect(codigo: 2, variante: nil) }
}

@available(macOS 14.0, *)
extension View {
    nonisolated public func paletteSelectionEffect(_ effect: PaletteSelectionEffect) -> some View { self }
}

// MARK: - como uma apresentação foi dispensada

@available(macOS 14.0, *)
public struct DismissBehavior: Sendable {
    internal let codigo: Int
    public static var interactive: DismissBehavior { DismissBehavior(codigo: 0) }
    public static var destructive: DismissBehavior { DismissBehavior(codigo: 1) }
}

private struct _MOSChaveDismissBehavior: TransactionKey {
    static var defaultValue: DismissBehavior { .interactive }
}

@available(macOS 14.0, *)
extension Transaction {
    public var dismissBehavior: DismissBehavior {
        get { self[_MOSChaveDismissBehavior.self] }
        set { self[_MOSChaveDismissBehavior.self] = newValue }
    }
}

// MARK: - onde a barra de abas está

@available(macOS 15.0, *)
public struct TabBarPlacement: Hashable {
    internal let codigo: Int
    public static var topBar: TabBarPlacement { TabBarPlacement(codigo: 0) }
    public static var sidebar: TabBarPlacement { TabBarPlacement(codigo: 1) }
    public static var bottomBar: TabBarPlacement { TabBarPlacement(codigo: 2) }
    public static var ornament: TabBarPlacement { TabBarPlacement(codigo: 3) }
    public static var pageIndicator: TabBarPlacement { TabBarPlacement(codigo: 4) }
}

@available(macOS 15.0, *)
extension EnvironmentValues {
    /// A TabView do mOS desenha as abas no topo da janela.
    public var tabBarPlacement: TabBarPlacement? { .topBar }
}

// MARK: - mostrar ou esconder uma janela pelo id

@available(macOS 15.0, *)
public struct DefaultWindowVisibilityToggleLabel: View {
    internal let windowID: String
    nonisolated public var body: some View { Text(windowID) }
}

@available(macOS 15.0, *)
public struct WindowVisibilityToggle<Label>: View where Label: View {
    internal let windowID: String
    internal let label: Label
    @Environment(\.openWindow) private var openWindow

    nonisolated public init(windowID: String) where Label == DefaultWindowVisibilityToggleLabel {
        self.windowID = windowID
        self.label = DefaultWindowVisibilityToggleLabel(windowID: windowID)
    }

    /// O mOS abre (ou traz para a frente) a janela da cena com esse id.
    nonisolated public var body: some View {
        Button(action: { openWindow(id: windowID) }) { label }
    }
}
