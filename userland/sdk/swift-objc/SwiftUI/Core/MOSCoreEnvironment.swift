// mOS — valores de ambiente e inicializadores que no SDK da Apple moram no mesmo módulo do tipo que estendem
// (SwiftUICore). Declarados no OpenSwiftUI (outro módulo), o nome mangled ganha contexto de extensão
// ($s7SwiftUI17EnvironmentValuesVAAE7dismiss... em vez de $s7SwiftUI17EnvironmentValuesV7dismiss...) e o app não
// acha o símbolo. Por isso moram aqui, no OpenSwiftUICore: dismiss/isPresented/dismissWindow (com DismissAction e
// DismissWindowAction), presentationMode, isScrollEnabled, scenePhase, _buttonBorderShape (com ButtonBorderShape),
// accessibilityVoiceOverEnabled, Color(_:bundle:), Color/Image de recurso do catálogo e Binding(get:set:) com
// Transaction. O comportamento continua o da UI do mOS (MOSPresentation.swift, MOSLote1.swift...).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import Foundation
public import DeveloperToolsSupport

// MARK: - DismissAction / DismissWindowAction

/// A ação que fecha a apresentação atual (folha) ou, fora dela, não faz nada.
@available(macOS 12.0, *)
public struct DismissAction {
    package var action: (() -> Void)?
    package init(action: (() -> Void)?) { self.action = action }
    public func callAsFunction() { action?() }
}

/// Fecha uma janela pelo id (o mOS só tem a janela do hosting; sem cena com esse id, não faz nada).
@available(macOS 14.0, *)
public struct DismissWindowAction {
    package init() {}
    public func callAsFunction() {}
    public func callAsFunction(id: String) {}
    public func callAsFunction<D>(id: String, value: D) where D: Decodable, D: Encodable, D: Hashable {}
    public func callAsFunction<D>(value: D) where D: Decodable, D: Encodable, D: Hashable {}
}

private struct MOSDismissKey: EnvironmentKey {
    static var defaultValue: DismissAction { DismissAction(action: nil) }
}
private struct MOSIsPresentedKey: EnvironmentKey {
    static var defaultValue: Bool { false }
}

@available(macOS 12.0, *)
extension EnvironmentValues {
    public var dismiss: DismissAction {
        get { self[MOSDismissKey.self] }
        set { self[MOSDismissKey.self] = newValue }
    }
    public var isPresented: Bool {
        get { self[MOSIsPresentedKey.self] }
        set { self[MOSIsPresentedKey.self] = newValue }
    }
    @available(macOS 14.0, *)
    public var dismissWindow: DismissWindowAction { DismissWindowAction() }
}

// MARK: - PresentationMode (API antiga do dismiss)

/// O modo de apresentação de uma view (API do macOS 10.15, anterior ao DismissAction).
@available(macOS 10.15, *)
public struct PresentationMode {
    var dismissAction: DismissAction
    /// Se a view está apresentada (dentro de uma folha).
    public private(set) var isPresented: Bool

    package init(isPresented: Bool, dismissAction: DismissAction) {
        self.isPresented = isPresented
        self.dismissAction = dismissAction
    }

    /// Fecha a apresentação (a mesma ação do `dismiss` do ambiente).
    public mutating func dismiss() {
        guard isPresented else { return }
        dismissAction()
    }
}

@available(macOS 10.15, *)
extension EnvironmentValues {
    /// Um binding para o modo de apresentação da view (lido do `isPresented`/`dismiss` do ambiente).
    public var presentationMode: Binding<PresentationMode> {
        let mode = PresentationMode(isPresented: isPresented, dismissAction: dismiss)
        return Binding(get: { mode }, set: { _ in })
    }
}

// MARK: - rolagem

private struct MOSScrollDisabledKey: EnvironmentKey { static var defaultValue: Bool { false } }

extension EnvironmentValues {
    /// Se a rolagem das ScrollView desta hierarquia está ligada (o ScrollView do mOS lê esta chave).
    @available(macOS 13.0, *)
    public var isScrollEnabled: Bool {
        get { !self[MOSScrollDisabledKey.self] }
        set { self[MOSScrollDisabledKey.self] = !newValue }
    }
}

// MARK: - ScenePhase

/// Em que fase está uma cena.
@available(macOS 11.0, *)
public enum ScenePhase: Comparable {
    case background
    case inactive
    case active
}

private struct MOSScenePhaseKey: EnvironmentKey {
    // no mOS a janela do hosting está na tela enquanto o app roda: a cena está ativa (o upstream começa em
    // .background, e um app que só trabalha em .active ficaria parado)
    static var defaultValue: ScenePhase { .active }
}

@available(macOS 11.0, *)
extension EnvironmentValues {
    public var scenePhase: ScenePhase {
        get { self[MOSScenePhaseKey.self] }
        set { self[MOSScenePhaseKey.self] = newValue }
    }
}

// MARK: - ButtonBorderShape (o tipo e a chave; a forma e o modificador ficam no OpenSwiftUI)

/// A forma da borda de um botão.
@available(macOS 12.0, *)
public struct ButtonBorderShape: Equatable, Sendable {
    package enum Guts: Equatable, Sendable {
        case automatic
        case capsule
        case roundedRectangleAutomatic
        case roundedRectangle(radius: CGFloat)
        case circle
    }

    package var guts: Guts
    package init(guts: Guts) { self.guts = guts }

    public static let automatic = ButtonBorderShape(guts: .automatic)
    public static let capsule = ButtonBorderShape(guts: .capsule)
    public static let roundedRectangle = ButtonBorderShape(guts: .roundedRectangleAutomatic)
    public static func roundedRectangle(radius: CGFloat) -> ButtonBorderShape {
        ButtonBorderShape(guts: .roundedRectangle(radius: radius))
    }
    @available(macOS 14.0, *)
    public static let circle = ButtonBorderShape(guts: .circle)
}

private struct MOSButtonBorderShapeKey: EnvironmentKey {
    static let defaultValue: ButtonBorderShape = .automatic
}

@available(macOS 12.0, *)
extension EnvironmentValues {
    @usableFromInline
    package var _buttonBorderShape: ButtonBorderShape {
        get { self[MOSButtonBorderShapeKey.self] }
        set { self[MOSButtonBorderShapeKey.self] = newValue }
    }
}

@available(macOS 12.0, *)
extension View {
    @inlinable
    nonisolated public func buttonBorderShape(_ shape: ButtonBorderShape) -> some View {
        environment(\._buttonBorderShape, shape)
    }
}

// MARK: - acessibilidade

@available(macOS 11.0, *)
extension EnvironmentValues {
    /// Se o VoiceOver está ligado. O mOS não tem leitor de tela: sempre falso.
    public var accessibilityVoiceOverEnabled: Bool { false }
    /// Se o Controle Assistivo está ligado. O mOS não o tem: sempre falso.
    public var accessibilitySwitchControlEnabled: Bool { false }
}

// MARK: - Color/Image de catálogo

@available(macOS 10.15, *)
extension Color {
    /// A cor de nome dado no catálogo do bundle (NSColor(named:bundle:) do AppKit do mOS); sem a cor, transparente.
    public init(_ name: String, bundle: Bundle? = nil) {
        if let c = NSColor(named: name, bundle: bundle) {
            self.init(nsColor: c)
        } else {
            self = .clear
        }
    }
}

@available(macOS 14.0, *)
extension Image {
    /// A imagem de um recurso de catálogo gerado pelo Xcode (nome + bundle).
    public init(_ resource: ImageResource) {
        self.init(resource.name, bundle: resource.bundle)
    }
}

@available(macOS 14.0, *)
extension Color {
    /// A cor de um recurso de catálogo gerado pelo Xcode (nome + bundle).
    public init(_ resource: ColorResource) {
        self.init(resource.name, bundle: resource.bundle)
    }
}

// MARK: - Binding(get:set:) com Transaction, sem @Sendable (a forma que os SDKs até o macOS 14 geram)

extension Binding {
    @_disfavoredOverload
    public init(get: @escaping () -> Value, set: @escaping (Value, Transaction) -> Void) {
        let box = _MOSBindingClosures(get: get, set: set)
        self.init(get: { box.get() }, set: { box.set($0, $1) })
    }
}

/// Guarda os fechos não-Sendable de Binding(get:set:) para repassá-los ao inicializador @Sendable do Core.
private final class _MOSBindingClosures<Value>: @unchecked Sendable {
    let get: () -> Value
    let set: (Value, Transaction) -> Void
    init(get: @escaping () -> Value, set: @escaping (Value, Transaction) -> Void) {
        self.get = get
        self.set = set
    }
}
// MARK: - menuIndicatorVisibility

private struct MOSMenuIndicatorKey: EnvironmentKey { static var defaultValue: Visibility { .automatic } }

@available(macOS 12.0, *)
extension EnvironmentValues {
    /// Se os menus (Menu) mostram o indicador de menu (a setinha). O Menu do mOS lê esta chave.
    public var menuIndicatorVisibility: Visibility {
        get { self[MOSMenuIndicatorKey.self] }
        set { self[MOSMenuIndicatorKey.self] = newValue }
    }
}

// MARK: - correção automática

private struct MOSDisableAutocorrectionKey: EnvironmentKey { static var defaultValue: Bool? { nil } }

extension EnvironmentValues {
    /// Se os campos de texto desta hierarquia desligam a correção automática. O mOS não tem corretor: só guarda.
    public var disableAutocorrection: Bool? {
        get { self[MOSDisableAutocorrectionKey.self] }
        set { self[MOSDisableAutocorrectionKey.self] = newValue }
    }
    @available(macOS 13.0, *)
    public var autocorrectionDisabled: Bool {
        get { self[MOSDisableAutocorrectionKey.self] ?? false }
        set { self[MOSDisableAutocorrectionKey.self] = newValue }
    }
}

// MARK: - OpenWindowAction

/// Abre uma janela de uma cena pelo id ou pelo valor apresentado. O mOS só tem a janela do hosting: com um
/// tratador instalado (o `_mosOpenWindowHandler`, do App do mOS) a ação vai para ele; sem, não faz nada.
@available(macOS 13.0, *)
public struct OpenWindowAction {
    package var handler: ((String?, AnyHashable?) -> Void)?
    package init(handler: ((String?, AnyHashable?) -> Void)?) { self.handler = handler }

    public func callAsFunction(id: String) { handler?(id, nil) }
    public func callAsFunction<D>(value: D) where D: Decodable, D: Encodable, D: Hashable { handler?(nil, AnyHashable(value)) }
    public func callAsFunction<D>(id: String, value: D) where D: Decodable, D: Encodable, D: Hashable {
        handler?(id, AnyHashable(value))
    }
}

/// O tratador de abertura de janelas do App do mOS (nil: openWindow não faz nada).
nonisolated(unsafe) package var _mosOpenWindowHandler: ((String?, AnyHashable?) -> Void)?

@available(macOS 13.0, *)
extension EnvironmentValues {
    public var openWindow: OpenWindowAction { OpenWindowAction(handler: _mosOpenWindowHandler) }
}

// MARK: - Color.gradient

@available(macOS 13.0, *)
extension Color {
    /// O degradê padrão de uma cor: um pouco mais claro em cima, a cor embaixo.
    public var gradient: AnyGradient {
        AnyGradient(Gradient(colors: [self.opacity(0.78), self]))
    }
}
// MARK: - List e acessibilidade de Text

private struct MOSListRowMinHeightKey: EnvironmentKey { static var defaultValue: CGFloat { 0 } }

extension EnvironmentValues {
    /// A altura mínima das linhas de List (o padrão do macOS é 0: a linha tem a altura do conteúdo).
    public var defaultMinListRowHeight: CGFloat {
        get { self[MOSListRowMinHeightKey.self] }
        set { self[MOSListRowMinHeightKey.self] = newValue }
    }
}

@available(macOS 11.0, *)
extension Text {
    /// O rótulo de acessibilidade do texto. O mOS não tem leitor de tela: o texto fica como é.
    public func accessibilityLabel(_ label: Text) -> Text { self }
    public func accessibilityLabel(_ labelKey: LocalizedStringKey) -> Text { self }
    @_disfavoredOverload
    public func accessibilityLabel<S>(_ label: S) -> Text where S: StringProtocol { self }
}
// MARK: - openSettings

/// A ação que abre a janela de Ajustes. Sem efeito no mOS: a cena Settings não vira janela (UI/MOSScenes.swift).
@available(macOS 14.0, *)
public struct OpenSettingsAction {
    package init() {}
    public func callAsFunction() {}
}

private struct MOSOpenSettingsKey: EnvironmentKey { static var defaultValue: OpenSettingsAction { OpenSettingsAction() } }

@available(macOS 14.0, *)
extension EnvironmentValues {
    public var openSettings: OpenSettingsAction { self[MOSOpenSettingsKey.self] }
}
#endif
