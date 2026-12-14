// mOS: lote 33 do SwiftUI. Os modificadores de janela das cenas (nível, papel no gerenciador, arrasto pelo fundo,
// posição e tamanho ideal, estilo dos rótulos da barra), a tarefa em segundo plano da cena, os valores de ambiente que
// faltavam e os campos antigos do ScrollView. O window server do mOS não tem níveis nem papéis de janela: os
// modificadores ficam registrados na cena, sem efeito na janela.
public import Foundation
public import OpenSwiftUICore

// MARK: - cenas

/// A raiz do conteúdo de uma janela, para quem calcula a posição dela.
@available(macOS 15.0, *)
public struct WindowLayoutRoot {
    internal let medir: (ProposedViewSize) -> CGSize
    internal init(medir: @escaping (ProposedViewSize) -> CGSize) { self.medir = medir }
    public func sizeThatFits(_ proposal: ProposedViewSize) -> CGSize { medir(proposal) }
}

@available(macOS 15.0, *)
extension Scene {
    nonisolated public func windowLevel(_ level: WindowLevel) -> some Scene { self }
    nonisolated public func windowBackgroundDragBehavior(_ behavior: WindowInteractionBehavior) -> some Scene { self }
    nonisolated public func windowManagerRole(_ role: WindowManagerRole) -> some Scene { self }
    nonisolated public func defaultWindowPlacement(
        _ makePlacement: @escaping (_ content: WindowLayoutRoot, _ context: WindowPlacementContext) -> WindowPlacement
    ) -> some Scene { self }
    nonisolated public func windowIdealPlacement(
        _ makePlacement: @escaping (_ content: WindowLayoutRoot, _ context: WindowPlacementContext) -> WindowPlacement
    ) -> some Scene { self }
    nonisolated public func windowIdealSize(_ idealSize: WindowIdealSize) -> some Scene { self }
}

@available(macOS 26.0, *)
extension Scene {
    nonisolated public func windowToolbarLabelStyle(fixed: ToolbarLabelStyle) -> some Scene { self }
    nonisolated public func windowToolbarLabelStyle(_ toolbarLabelStyle: Binding<ToolbarLabelStyle>) -> some Scene { self }
}

@available(macOS 13.0, *)
extension Scene {
    /// A tarefa que o sistema roda quando o app é acordado em segundo plano. O mOS não acorda apps assim: a ação não
    /// é chamada.
    nonisolated public func backgroundTask<D, R>(_ task: BackgroundTask<D, R>, action: @escaping @Sendable (D) async -> R)
        -> some Scene where D: Sendable, R: Sendable { self }
}

// MARK: - ambiente

private struct _MOSFerramentasDeEscritaKey: EnvironmentKey {
    static var defaultValue: WritingToolsBehavior? { nil }
}

private struct _MOSIndicadorDeNavegacaoKey: EnvironmentKey {
    static var defaultValue: Visibility { .automatic }
}

extension EnvironmentValues {
    /// O UserDefaults das AppStorage sem `store:`: o do `defaultAppStorage(_:)` da hierarquia, ou o padrão.
    @usableFromInline
    internal var defaultAppStorageDefaults: UserDefaults {
        get { _mosDefaultAppStorage ?? .standard }
        set { _mosDefaultAppStorage = newValue }
    }

    @available(macOS 15.0, *)
    public var writingToolsBehavior: WritingToolsBehavior? {
        get { self[_MOSFerramentasDeEscritaKey.self] }
        set { self[_MOSFerramentasDeEscritaKey.self] = newValue }
    }

    @available(macOS 15.0, *)
    @usableFromInline
    internal var _writingToolsBehavior: WritingToolsBehavior? {
        get { writingToolsBehavior }
        set { writingToolsBehavior = newValue }
    }

    /// Se a lista mostra o indicador de navegação (o chevron) nas linhas.
    @available(macOS 14.0, *)
    public var navigationIndicatorVisibility: Visibility {
        get { self[_MOSIndicadorDeNavegacaoKey.self] }
        set { self[_MOSIndicadorDeNavegacaoKey.self] = newValue }
    }

    /// O contexto da busca na janela. Sem barra de busca do sistema, não há contexto.
    @available(macOS 26.0, *)
    public var findContext: FindContext? { nil }

    /// O OpenDocumentAction não guarda nada (o init dele é do MainActor; o getter do SDK não é): o valor vazio.
    @available(macOS 13.0, *)
    public var openDocument: OpenDocumentAction { unsafeBitCast((), to: OpenDocumentAction.self) }
}

// MARK: - ScrollView

extension ScrollView {
    @available(*, deprecated, message: "This SPI is no longer supported. Use safeAreaInsets() or contentMargins() instead.")
    public var _contentInsets: EdgeInsets {
        get { EdgeInsets() }
        set {}
    }
    @available(*, deprecated, message: "This SPI is no longer supported. Use safeAreaInsets() or contentMargins() instead.")
    public var _automaticallyAdjustsContentInsets: Bool {
        get { true }
        set {}
    }
    @available(*, deprecated, message: "This SPI is no longer supported. Use scrollBounceBehavior() instead.")
    public var _alwaysBounceAxes: Axis.Set {
        get { [] }
        set {}
    }
    @available(macOS 13.0, *)
    @usableFromInline
    internal func scrollDisabled(_ disabled: Bool) -> ScrollView<Content> {
        var c = self
        if disabled { c.axes = [] }
        return c
    }
}
