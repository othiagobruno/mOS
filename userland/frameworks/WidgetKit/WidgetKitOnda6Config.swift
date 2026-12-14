// mOS — overlay Swift do WidgetKit: as configurações de widget (StaticConfiguration, IntentConfiguration), os
// modificadores de WidgetConfiguration e de ControlWidgetConfiguration, o ponto de entrada da extensão
// (Widget.main, WidgetBundle.main, ControlWidget.main), os valores de ambiente do widget, os modificadores de View,
// o AccessoryWidgetBackground e as prévias (WidgetPreviewContext, PreviewTimelineBuilder). Assinaturas do
// WidgetKit.swiftinterface do SDK; código do mOS.
//
// O Widget, o WidgetBundle, o ControlWidget e os protocolos WidgetConfiguration/ControlWidgetConfiguration são do
// SwiftUI do mOS (userland/sdk/swift-objc/SwiftUI/UI/MOSFrenteWidget.swift e UI/Abi/MOSAbiFatia6.swift). Sem o host
// de widgets, a configuração guarda o que o app declarou (tipo, provedor, conteúdo, nome, famílias) e o modo de
// desenho é sempre o de cores (fullColor): os modificadores que só valem nos modos de destaque ou dentro do host
// (widgetAccentable, widgetURL, widgetAccentedRenderingMode...) não mudam a view, como no macOS em fullColor.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - configurações modificadas (o resultado opaco dos modificadores)

/// Uma configuração de widget com um atributo a mais (nome, descrição, famílias...). O corpo é a própria base.
@available(macOS 11.0, *)
@MainActor @preconcurrency
internal struct _MOSWidgetModificada<Base>: WidgetConfiguration where Base: WidgetConfiguration {
    internal let base: Base
    internal let atributo: String
    internal let valor: Any?

    internal init(base: Base, atributo: String, valor: Any?) {
        self.base = base
        self.atributo = atributo
        self.valor = valor
    }

    internal var body: Base { return base }
}

/// O mesmo para as configurações de controle.
@available(macOS 26.0, *)
@MainActor @preconcurrency
internal struct _MOSControleModificado<Base>: ControlWidgetConfiguration where Base: ControlWidgetConfiguration {
    internal let base: Base
    internal let atributo: String
    internal let valor: Any?

    internal init(base: Base, atributo: String, valor: Any?) {
        self.base = base
        self.atributo = atributo
        self.valor = valor
    }

    internal var body: Base { return base }
}

// MARK: - StaticConfiguration e IntentConfiguration

/// A configuração de um widget sem opções do usuário.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
@MainActor @preconcurrency
public struct StaticConfiguration<Content>: WidgetConfiguration where Content: View {
    internal let _kind: String
    internal let _provedor: Any
    /// a view de uma entrada (nil se a entrada não é do provedor)
    internal let _conteudo: (Any) -> Content?

    /// sem host de widgets, a configuração não desce a outra: o corpo é a configuração vazia do SwiftUI do mOS
    @MainActor @preconcurrency public var body: some WidgetConfiguration {
        _MOSWidgetConfiguracaoVazia()
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension StaticConfiguration {
    @MainActor @preconcurrency
    public init<Provider>(kind: String, provider: Provider,
                          @ViewBuilder content: @escaping (Provider.Entry) -> Content) where Provider: TimelineProvider {
        self._kind = kind
        self._provedor = provider
        self._conteudo = { entrada in (entrada as? Provider.Entry).map(content) }
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension StaticConfiguration: @unchecked Sendable {}

/// A configuração de um widget que o usuário configura com uma intenção do Intents.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
@MainActor @preconcurrency
public struct IntentConfiguration<Intent, Content>: WidgetConfiguration where Intent: INIntent, Content: View {
    internal let _kind: String
    internal let _provedor: Any
    internal let _conteudo: (Any) -> Content?

    @MainActor @preconcurrency public var body: some WidgetConfiguration {
        _MOSWidgetConfiguracaoVazia()
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension IntentConfiguration {
    @MainActor @preconcurrency
    public init<Provider>(kind: String, intent: Intent.Type, provider: Provider,
                          @ViewBuilder content: @escaping (Provider.Entry) -> Content)
        where Intent == Provider.Intent, Provider: IntentTimelineProvider {
        self._kind = kind
        self._provedor = provider
        self._conteudo = { entrada in (entrada as? Provider.Entry).map(content) }
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension IntentConfiguration: @unchecked Sendable {}

// MARK: - modificadores de WidgetConfiguration

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetConfiguration {
    @MainActor @preconcurrency
    public func configurationDisplayName(_ displayName: Text) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "configurationDisplayName", valor: displayName)
    }

    @MainActor @preconcurrency
    public func configurationDisplayName(_ displayNameKey: LocalizedStringKey) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "configurationDisplayName", valor: Text(displayNameKey))
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public func configurationDisplayName<S>(_ displayName: S) -> some WidgetConfiguration where S: StringProtocol {
        _MOSWidgetModificada(base: self, atributo: "configurationDisplayName", valor: Text(displayName))
    }

    @MainActor @preconcurrency
    public func description(_ description: Text) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "description", valor: description)
    }

    @MainActor @preconcurrency
    public func description(_ descriptionKey: LocalizedStringKey) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "description", valor: Text(descriptionKey))
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public func description<S>(_ description: S) -> some WidgetConfiguration where S: StringProtocol {
        _MOSWidgetModificada(base: self, atributo: "description", valor: Text(description))
    }

    @MainActor @preconcurrency
    public func supportedFamilies(_ families: [WidgetFamily]) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "supportedFamilies", valor: families)
    }

    @MainActor @preconcurrency
    public func onBackgroundURLSessionEvents(matching matchingString: String,
                                             _ urlSessionEvent: @escaping (_ identifier: String,
                                                                           _ completion: @escaping () -> Void) -> Void)
        -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "onBackgroundURLSessionEvents",
                             valor: (matchingString, urlSessionEvent))
    }

    @MainActor @preconcurrency
    public func onBackgroundURLSessionEvents(matching matchingBlock: ((_ identifier: String) -> Bool)? = nil,
                                             _ urlSessionEvent: @escaping (_ identifier: String,
                                                                           _ completion: @escaping () -> Void) -> Void)
        -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "onBackgroundURLSessionEvents",
                             valor: (matchingBlock, urlSessionEvent))
    }

    @available(iOS 18.0, macOS 15.0, visionOS 26.0, *)
    @MainActor @preconcurrency
    public func promptsForUserConfiguration() -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "promptsForUserConfiguration", valor: true)
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetConfiguration {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public func contentMarginsDisabled() -> some WidgetConfiguration {
        _contentMarginsDisabled()
    }

    @available(iOS 17.0, watchOS 10.0, macOS 14.0, *)
    @MainActor @preconcurrency
    public func _contentMarginsDisabled() -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "contentMarginsDisabled", valor: true)
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetConfiguration {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public func containerBackgroundRemovable(_ isRemovable: Bool = true) -> some WidgetConfiguration {
        _containerBackgroundRemovable(isRemovable)
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetConfiguration {
    @available(iOS 17.0, watchOS 10.0, macOS 14.0, *)
    @MainActor @preconcurrency
    public func _containerBackgroundRemovable(_ isRemovable: Bool) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "containerBackgroundRemovable", valor: isRemovable)
    }
}

@available(iOS 18.0, macOS 26.0, *)
extension WidgetConfiguration {
    @MainActor @preconcurrency
    public func supplementalActivityFamilies(_ families: [ActivityFamily]) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "supplementalActivityFamilies", valor: families)
    }
}

@available(iOS 26.0, macOS 26.0, visionOS 26.0, watchOS 26.0, *)
extension WidgetConfiguration {
    @MainActor @preconcurrency
    public func pushHandler(_ pushHandlerType: any WidgetPushHandler.Type) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "pushHandler", valor: pushHandlerType)
    }
}

// MARK: - modificadores de ControlWidgetConfiguration

@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
extension ControlWidgetConfiguration {
    @MainActor @preconcurrency
    public func displayName(_ displayName: LocalizedStringResource) -> some ControlWidgetConfiguration {
        _MOSControleModificado(base: self, atributo: "displayName", valor: displayName)
    }

    @MainActor @preconcurrency
    public func description(_ description: LocalizedStringResource) -> some ControlWidgetConfiguration {
        _MOSControleModificado(base: self, atributo: "description", valor: description)
    }

    @MainActor @preconcurrency
    public func promptsForUserConfiguration() -> some ControlWidgetConfiguration {
        _MOSControleModificado(base: self, atributo: "promptsForUserConfiguration", valor: true)
    }

    @MainActor @preconcurrency
    public func pushHandler(_ pushHandlerType: any ControlPushHandler.Type) -> some ControlWidgetConfiguration {
        _MOSControleModificado(base: self, atributo: "pushHandler", valor: pushHandlerType)
    }
}

// MARK: - ponto de entrada da extensão

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension Widget {
    /// O @main de uma extensão de widget: cria o widget e espera o host, como a extensão do macOS espera o chronod.
    /// No mOS nenhum host conecta; a thread principal fica no laço da fila principal (include/WidgetKit_mos.h).
    @MainActor @preconcurrency
    public static func main() {
        let widget = Self()
        withExtendedLifetime(widget) { _mos_wk_esperar() }
    }
}

@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
extension ControlWidget {
    @MainActor @preconcurrency
    public static func main() {
        let controle = Self()
        withExtendedLifetime(controle) { _mos_wk_esperar() }
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetBundle {
    @MainActor @preconcurrency
    public static func main() {
        let conjunto = Self()
        withExtendedLifetime(conjunto) { _mos_wk_esperar() }
    }
}

// MARK: - valores de ambiente

private struct _MOSWidgetFamilyKey: EnvironmentKey {
    static var defaultValue: WidgetFamily { .systemSmall }
}

private struct _MOSWidgetRenderingModeKey: EnvironmentKey {
    static var defaultValue: WidgetRenderingMode { .fullColor }
}

@available(iOS 18.0, macOS 26.0, *)
private struct _MOSActivityFamilyKey: EnvironmentKey {
    static var defaultValue: ActivityFamily { .medium }
}

private struct _MOSActivityUpdateReducedKey: EnvironmentKey {
    static var defaultValue: Bool { false }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension EnvironmentValues {
    /// a família do widget que está sendo desenhado
    public var widgetFamily: WidgetFamily {
        self[_MOSWidgetFamilyKey.self]
    }
}

@available(iOS 16.0, watchOS 9.0, macOS 13.0, visionOS 26.0, *)
extension EnvironmentValues {
    public var widgetRenderingMode: WidgetRenderingMode {
        get { self[_MOSWidgetRenderingModeKey.self] }
        set { self[_MOSWidgetRenderingModeKey.self] = newValue }
    }
}

@available(iOS 17.0, watchOS 10.0, macOS 14.0, visionOS 26.0, *)
extension EnvironmentValues {
    public var widgetContentMargins: EdgeInsets {
        self[WidgetContentMarginsKey.self]
    }

    @usableFromInline
    internal struct WidgetContentMarginsKey: EnvironmentKey {
        /// a margem padrão de um widget do sistema (16 pt em cada borda; o valor do WidgetKit não foi conferido)
        @usableFromInline
        internal static var defaultValue: EdgeInsets {
            EdgeInsets(top: 16, leading: 16, bottom: 16, trailing: 16)
        }
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension EnvironmentValues {
    @usableFromInline
    internal struct ShowsWidgetBackgroundKey: EnvironmentKey {
        /// o fundo do contêiner aparece, a menos que o host o tire (StandBy, tela de bloqueio)
        @usableFromInline
        internal static var defaultValue: Bool = true
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension EnvironmentValues {
    @_alwaysEmitIntoClient
    public var showsWidgetContainerBackground: Bool {
        self[ShowsWidgetBackgroundKey.self]
    }
}

@available(iOS 18.0, macOS 26.0, *)
extension EnvironmentValues {
    public var activityFamily: ActivityFamily {
        get { self[_MOSActivityFamilyKey.self] }
        set { self[_MOSActivityFamilyKey.self] = newValue }
    }
}

/// As famílias de Live Activity que o host aceita.
@available(iOS 18.0, macOS 26.0, *)
public struct SupportedActivityFamiliesEnvironmentKey: EnvironmentKey {
    public static var defaultValue: Set<ActivityFamily> { [.medium] }
}

@available(iOS 18.0, macOS 26.0, *)
extension EnvironmentValues {
    public var supportedActivityFamilies: Set<ActivityFamily> {
        get { self[SupportedActivityFamiliesEnvironmentKey.self] }
        set { self[SupportedActivityFamiliesEnvironmentKey.self] = newValue }
    }
}

@available(iOS 18.0, macOS 26.0, *)
extension EnvironmentValues {
    public var isActivityUpdateReduced: Bool {
        get { self[_MOSActivityUpdateReducedKey.self] }
        set { self[_MOSActivityUpdateReducedKey.self] = newValue }
    }
}

// MARK: - modificadores de View

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension View {
    /// O endereço que o host abre quando o usuário toca no widget; sem host, a view fica igual.
    @MainActor @preconcurrency
    public func widgetURL(_ url: URL?) -> some View {
        self
    }
}

@available(iOS 16.0, watchOS 9.0, macOS 13.0, visionOS 26.0, *)
extension View {
    /// Marca a view para a cor de destaque; só vale no modo accented, e o mOS desenha sempre em fullColor.
    @MainActor @preconcurrency
    public func widgetAccentable(_ accentable: Bool = true) -> some View {
        self
    }
}

@available(iOS 18.0, watchOS 11.0, macOS 15.0, visionOS 26.0, *)
extension Image {
    /// O modo da imagem no desenho com destaque; em fullColor (o único do mOS) a imagem fica como é.
    public func widgetAccentedRenderingMode(_ renderingMode: WidgetAccentedRenderingMode?) -> some View {
        self
    }
}

@available(iOS 18.0, macOS 26.0, *)
extension View {
    /// O estado que a Central de Controle mostra quando o controle muda; o mOS não tem a Central de Controle.
    @MainActor @preconcurrency
    public func controlWidgetStatus(_ status: Text) -> some View {
        self
    }

    @MainActor @preconcurrency
    public func controlWidgetStatus(_ statusKey: LocalizedStringKey) -> some View {
        self
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public func controlWidgetStatus<S>(_ status: S) -> some View where S: StringProtocol {
        self
    }
}

@available(iOS 18.0, macOS 26.0, *)
extension View {
    /// A dica de ação que a Central de Controle mostra; o mOS não tem a Central de Controle.
    @MainActor @preconcurrency
    public func controlWidgetActionHint(_ hint: Text) -> some View {
        self
    }

    @MainActor @preconcurrency
    public func controlWidgetActionHint(_ hintKey: LocalizedStringKey) -> some View {
        self
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public func controlWidgetActionHint<S>(_ hint: S) -> some View where S: StringProtocol {
        self
    }
}

@available(iOS 16.1, macOS 26.0, *)
extension View {
    /// A cor de fundo de uma Live Activity, que só o host desenha.
    @MainActor @preconcurrency
    public func activityBackgroundTint(_ color: Color?) -> some View {
        self
    }

    /// A cor do botão de sistema de uma Live Activity, que só o host desenha.
    @MainActor @preconcurrency
    public func activitySystemActionForegroundColor(_ color: Color?) -> some View {
        self
    }
}

// MARK: - AccessoryWidgetBackground

/// O fundo padrão de um widget acessório: uma camada translúcida da cor primária.
@available(iOS 16.0, watchOS 9.0, macOS 13.0, visionOS 26.0, *)
@MainActor @preconcurrency
public struct AccessoryWidgetBackground: View {
    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency public var body: some View {
        Color.primary.opacity(0.15)
    }
}

@available(iOS 16.0, watchOS 9.0, macOS 13.0, visionOS 26.0, *)
extension AccessoryWidgetBackground: Sendable {}

// MARK: - prévias

/// a chave com que a prévia leva a família do widget
internal struct _MOSWidgetFamilyPreviewKey: PreviewContextKey {
    static var defaultValue: WidgetFamily? { nil }
}

/// O contexto da prévia de um widget numa família.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, visionOS 26.0, *)
public struct WidgetPreviewContext: PreviewContext {
    internal let _family: WidgetFamily

    public init(family: WidgetFamily) {
        self._family = family
    }

    public subscript<Key>(key: Key.Type) -> Key.Value where Key: PreviewContextKey {
        if ObjectIdentifier(Key.self) == ObjectIdentifier(_MOSWidgetFamilyPreviewKey.self),
           let v = Optional(_family) as? Key.Value {
            return v
        }
        return Key.defaultValue
    }
}

/// O construtor da lista de entradas de uma prévia (#Preview(as:widget:timeline:)).
@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
@resultBuilder public struct PreviewTimelineBuilder {
    @_alwaysEmitIntoClient public static func buildBlock() -> [any TimelineEntry] {
        []
    }

    public static func buildExpression(_ entry: some TimelineEntry) -> [any TimelineEntry] {
        [entry]
    }

    public static func buildPartialBlock(first: [any TimelineEntry]) -> [any TimelineEntry] {
        first
    }

    public static func buildPartialBlock(accumulated: [any TimelineEntry],
                                         next: [any TimelineEntry]) -> [any TimelineEntry] {
        accumulated + next
    }

    public static func buildArray(_ components: [[any TimelineEntry]]) -> [any TimelineEntry] {
        components.flatMap { $0 }
    }
}
