// mOS — refreshable e RefreshAction (macOS 12+) com as assinaturas da Apple.
// O modificador põe a ação no ambiente (`\.refresh`); quem lê o ambiente (um botão de recarregar do app, por exemplo)
// chama `await refresh?()`. Como no macOS, a lista não ganha o gesto de puxar para atualizar.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore

@available(macOS 12.0, *)
public struct RefreshAction: Sendable {
    let acao: @Sendable () async -> Void
    public func callAsFunction() async { await acao() }
}

private struct MOSRefreshActionKey: EnvironmentKey {
    static var defaultValue: RefreshAction? { nil }
}

@available(macOS 12.0, *)
extension EnvironmentValues {
    public var refresh: RefreshAction? {
        get { self[MOSRefreshActionKey.self] }
    }
    var _mosRefresh: RefreshAction? {
        get { self[MOSRefreshActionKey.self] }
        set { self[MOSRefreshActionKey.self] = newValue }
    }
}

@available(macOS 12.0, *)
extension View {
    nonisolated public func refreshable(@_inheritActorContext action: @escaping @Sendable () async -> Void) -> some View {
        environment(\._mosRefresh, RefreshAction(acao: action))
    }
}
#endif
