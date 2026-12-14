// mOS — modificadores de View e de Scene que os apps pedem e que não mudam o desenho no mOS. A barra de ferramentas
// do mOS não tem fundo próprio nem esquema de cor por barra. As cenas não são restauradas entre sessões. O teclado é
// físico e o rótulo da tecla Enter não aparece. Esses modificadores aceitam o valor e devolvem a view sem mudança, como
// a Apple faz nas plataformas em que a opção não se aplica.
public import Foundation
public import OpenSwiftUICore

/// O papel de uma view num par rótulo e conteúdo da acessibilidade.
@frozen public enum AccessibilityLabeledPairRole: Hashable, Sendable {
    case label
    case content
}

extension View {
    nonisolated public func submitLabel(_ submitLabel: SubmitLabel) -> some View { self }
    nonisolated public func toolbarRole(_ role: ToolbarRole) -> some View { self }
    nonisolated public func buttonSizing(_ sizing: ButtonSizing) -> some View { self }
    nonisolated public func dragConfiguration(_ configuration: DragConfiguration) -> some View { self }
    nonisolated public func dragPreviewsFormation(_ formation: DragDropPreviewsFormation) -> some View { self }
    nonisolated public func toolbarBackground(_ visibility: Visibility, for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func toolbarBackgroundVisibility(_ visibility: Visibility, for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func toolbarColorScheme(_ colorScheme: ColorScheme?, for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func toolbar(_ visibility: Visibility, for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func scrollEdgeEffectStyle(_ style: ScrollEdgeEffectStyle?, for edges: Edge.Set) -> some View { self }
    nonisolated public func accessibilityLabeledPair<ID>(role: AccessibilityLabeledPairRole, id: ID,
                                                         in namespace: Namespace.ID) -> some View where ID: Hashable { self }
    nonisolated public func navigationBarTitleDisplayMode(_ displayMode: NavigationBarItem.TitleDisplayMode) -> some View { self }
    nonisolated public func presentationContentInteraction(_ behavior: PresentationContentInteraction) -> some View { self }
    nonisolated public func windowToolbarFullScreenVisibility(_ visibility: WindowToolbarFullScreenVisibility) -> some View { self }
}

extension Scene {
    nonisolated public func restorationBehavior(_ behavior: SceneRestorationBehavior) -> some Scene { self }
    nonisolated public func defaultLaunchBehavior(_ behavior: SceneLaunchBehavior) -> some Scene { self }
}
