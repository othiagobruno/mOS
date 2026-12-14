// mOS — lote 15 do SwiftUI: propriedades públicas de EnvironmentValues que o SDK exporta e o mOS ainda não tinha,
// com as assinaturas do x86_64-apple-macos.swiftinterface. As que o SDK tem com setter guardam o valor numa chave de
// ambiente própria, e as views filhas leem o que um ancestral pôs; as só de leitura devolvem o valor do macOS
// (barra de abas sem seções, várias janelas, sem cena remota nem autenticação de usuário).
//  - O mOS ainda não liga as barras de rolagem a verticalScrollIndicatorVisibility e companhia: o valor fica no
//    ambiente para quem o ler, mas o ScrollView desenha as barras como antes.
public import Foundation
public import CoreGraphics
public import OpenSwiftUICore

private struct _MOSIndicadorVerticalKey: EnvironmentKey { static let defaultValue: ScrollIndicatorVisibility = .automatic }
private struct _MOSIndicadorHorizontalKey: EnvironmentKey { static let defaultValue: ScrollIndicatorVisibility = .automatic }
private struct _MOSQuicarVerticalKey: EnvironmentKey { static let defaultValue: ScrollBounceBehavior = .automatic }
private struct _MOSQuicarHorizontalKey: EnvironmentKey { static let defaultValue: ScrollBounceBehavior = .automatic }
private struct _MOSAlinhamentoTituloKey: EnvironmentKey { static let defaultValue: ToolbarTitleAlignment = .automatic }
private struct _MOSAfinidadeSelecaoKey: EnvironmentKey { static let defaultValue: TextSelectionAffinity = .automatic }
private struct _MOSRecursosReduzidosKey: EnvironmentKey { static let defaultValue = false }
private struct _MOSTecladoRolagemKey: EnvironmentKey { static let defaultValue: ScrollDismissesKeyboardMode = .automatic }
private struct _MOSCenaCapturadaKey: EnvironmentKey { static let defaultValue = false }
private struct _MOSIndicadorLinkKey: EnvironmentKey { static let defaultValue: Visibility = .automatic }
private struct _MOSLimitesRastreioKey: EnvironmentKey { static let defaultValue: Set<WorldTrackingLimitation> = [] }

extension EnvironmentValues {
    // MARK: rolagem

    @available(macOS 13.0, *)
    public var verticalScrollIndicatorVisibility: ScrollIndicatorVisibility {
        get { self[_MOSIndicadorVerticalKey.self] }
        set { self[_MOSIndicadorVerticalKey.self] = newValue }
    }
    @available(macOS 13.0, *)
    public var horizontalScrollIndicatorVisibility: ScrollIndicatorVisibility {
        get { self[_MOSIndicadorHorizontalKey.self] }
        set { self[_MOSIndicadorHorizontalKey.self] = newValue }
    }
    @available(macOS 13.3, *)
    public var verticalScrollBounceBehavior: ScrollBounceBehavior {
        get { self[_MOSQuicarVerticalKey.self] }
        set { self[_MOSQuicarVerticalKey.self] = newValue }
    }
    @available(macOS 13.3, *)
    public var horizontalScrollBounceBehavior: ScrollBounceBehavior {
        get { self[_MOSQuicarHorizontalKey.self] }
        set { self[_MOSQuicarHorizontalKey.self] = newValue }
    }
    @available(macOS 13.0, *)
    public var scrollDismissesKeyboardMode: ScrollDismissesKeyboardMode {
        get { self[_MOSTecladoRolagemKey.self] }
        set { self[_MOSTecladoRolagemKey.self] = newValue }
    }

    // MARK: texto e barras

    @available(macOS 27.2, *)
    public var toolbarTitleAlignment: ToolbarTitleAlignment {
        get { self[_MOSAlinhamentoTituloKey.self] }
        set { self[_MOSAlinhamentoTituloKey.self] = newValue }
    }
    @available(macOS 15.0, *)
    public var textSelectionAffinity: TextSelectionAffinity {
        get { self[_MOSAfinidadeSelecaoKey.self] }
        set { self[_MOSAfinidadeSelecaoKey.self] = newValue }
    }
    @available(macOS 15.0, *)
    public var writingToolsBehavior: WritingToolsBehavior? { nil }
    @available(macOS 15.0, *)
    public var toolbarLabelStyle: ToolbarLabelStyle? { nil }
    @available(macOS 26.0, *)
    public var tabViewBottomAccessoryPlacement: TabViewBottomAccessoryPlacement? { nil }
    @available(macOS 15.0, *)
    public var isTabBarShowingSections: Bool { false }
    @available(macOS 27.0, *)
    public var isTabViewSidebarAvailable: Bool { false }
    @available(macOS 26.0, *)
    public var labelReservedIconWidth: CGFloat? { nil }
    @available(macOS 14.0, *)
    public var navigationLinkIndicatorVisibility: Visibility {
        get { self[_MOSIndicadorLinkKey.self] }
        set { self[_MOSIndicadorLinkKey.self] = newValue }
    }

    // MARK: busca

    @available(macOS 13.0, *)
    public var searchSuggestionsPlacement: SearchSuggestionsPlacement { .automatic }
    /// Sem um campo de busca ativo acima, a ação não faz nada (como no macOS fora de um .searchable).
    @available(macOS 12.0, *)
    public var dismissSearch: DismissSearchAction { DismissSearchAction(acao: nil) }

    // MARK: cenas, janelas e sistema

    @available(macOS 13.0, *)
    public var supportsMultipleWindows: Bool { true }
    @available(macOS 26.0, *)
    public var supportsRemoteScenes: Bool { false }
    @available(macOS 15.0, *)
    public var isUserAuthenticationEnabled: Bool { false }
    @available(macOS 27.0, *)
    public var systemPrefersReducedResourceUsage: Bool {
        get { self[_MOSRecursosReduzidosKey.self] }
        set { self[_MOSRecursosReduzidosKey.self] = newValue }
    }
    @available(macOS 15.0, *)
    public var isSceneCaptured: Bool {
        get { self[_MOSCenaCapturadaKey.self] }
        set { self[_MOSCenaCapturadaKey.self] = newValue }
    }
    @available(macOS 26.0, *)
    public var remoteDeviceIdentifier: RemoteDeviceIdentifier? { nil }

    // MARK: outras plataformas (o Mac não tem lápis, espaço imersivo nem rastreio do mundo)

    @available(macOS 14.5, *)
    public var preferredPencilSqueezeAction: PencilPreferredAction { .ignore }
    @available(macOS 14.0, *)
    public var preferredPencilDoubleTapAction: PencilPreferredAction { .ignore }
    @available(macOS 14.0, *)
    public var openImmersiveSpace: OpenImmersiveSpaceAction { OpenImmersiveSpaceAction() }
    @available(macOS 14.0, *)
    public var dismissImmersiveSpace: DismissImmersiveSpaceAction { DismissImmersiveSpaceAction() }
    @available(macOS 26.0, *)
    public var worldTrackingLimitations: Set<WorldTrackingLimitation> {
        get { self[_MOSLimitesRastreioKey.self] }
        set { self[_MOSLimitesRastreioKey.self] = newValue }
    }
}
