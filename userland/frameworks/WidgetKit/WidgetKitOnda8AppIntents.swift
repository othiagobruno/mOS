// mOS — overlay Swift do WidgetKit, onda 8: os widgets configurados por App Intents (AppIntentConfiguration,
// AppIntentTimelineProvider, AppIntentRecommendation), a relevância por WidgetConfigurationIntent, os widgets de
// relevância do watchOS (RelevanceConfiguration, RelevanceEntriesProvider e o contexto), o provedor de valor dos
// controles configuráveis (AppIntentControlValueProvider), a configuração por intenção de WidgetInfo e de ControlInfo
// e os construtores de prévia (#Preview) de widget. Assinaturas do WidgetKit.swiftinterface do SDK; código do mOS.
//
// Sem o host de widgets, a configuração guarda o tipo, o provedor e o conteúdo, como as de WidgetKitOnda6Config.swift.
// A prévia guarda o widget e as entradas na Preview do DeveloperToolsSupport do mOS, que ninguém desenha (não há
// canvas do Xcode).
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics
public import AppIntents
public import DeveloperToolsSupport

// MARK: - recomendação

/// Uma configuração sugerida de um widget configurável por App Intent.
@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
public struct AppIntentRecommendation<Intent> where Intent: WidgetConfigurationIntent {
    internal let _intencao: Intent
    internal let _descricao: Text

    public init(intent: Intent, description: Text) {
        self._intencao = intent
        self._descricao = description
    }

    public init(intent: Intent, description: LocalizedStringKey) {
        self.init(intent: intent, description: Text(description))
    }

    @_disfavoredOverload @_alwaysEmitIntoClient
    public init(intent: Intent, description: LocalizedStringResource) {
        self.init(intent: intent, description: Text(description))
    }

    @_disfavoredOverload
    public init(intent: Intent, description: some StringProtocol) {
        self.init(intent: intent, description: Text(description))
    }
}

// MARK: - provedor por App Intent

/// Quem fornece as entradas de um widget configurável por um WidgetConfigurationIntent.
@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
public protocol AppIntentTimelineProvider {
    associatedtype Entry: TimelineEntry
    associatedtype Intent: WidgetConfigurationIntent
    typealias Context = TimelineProviderContext
    func recommendations() -> [AppIntentRecommendation<Self.Intent>]
    func placeholder(in context: Self.Context) -> Self.Entry
    func snapshot(for configuration: Self.Intent, in context: Self.Context) async -> Self.Entry
    func timeline(for configuration: Self.Intent, in context: Self.Context) async -> Timeline<Self.Entry>
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    func relevance() async -> WidgetRelevance<Self.Intent>
}

@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
extension AppIntentTimelineProvider {
    /// sem relevância declarada: nenhum motivo
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    public func relevance() async -> WidgetRelevance<Self.Intent> {
        WidgetRelevance<Self.Intent>([])
    }
}

@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
extension AppIntentTimelineProvider {
    /// sem recomendações: o usuário configura o widget à mão
    @available(iOS 17.0, macOS 14.0, visionOS 26.0, *)
    public func recommendations() -> [AppIntentRecommendation<Self.Intent>] { [] }
}

// MARK: - AppIntentConfiguration

/// A configuração de um widget que o usuário configura com um WidgetConfigurationIntent.
@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
@MainActor @preconcurrency
public struct AppIntentConfiguration<Intent, Content>: WidgetConfiguration
    where Intent: WidgetConfigurationIntent, Content: View {
    internal let _kind: String
    internal let _provedor: Any
    /// a view de uma entrada (nil se a entrada não é do provedor)
    internal let _conteudo: (Any) -> Content?

    /// sem host de widgets, a configuração não desce a outra: o corpo é a configuração vazia do SwiftUI do mOS
    @MainActor @preconcurrency public var body: some WidgetConfiguration {
        _MOSWidgetConfiguracaoVazia()
    }
}

@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
extension AppIntentConfiguration {
    @MainActor @preconcurrency
    public init<Provider>(kind: String, intent: Intent.Type = Intent.self, provider: Provider,
                          @ViewBuilder content: @escaping (Provider.Entry) -> Content)
        where Intent == Provider.Intent, Provider: AppIntentTimelineProvider {
        self._kind = kind
        self._provedor = provider
        self._conteudo = { entrada in (entrada as? Provider.Entry).map(content) }
    }
}

@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
extension AppIntentConfiguration: @unchecked Sendable {}

// MARK: - relevância por App Intent

@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
extension WidgetRelevanceAttribute where Configuration: WidgetConfigurationIntent {
    public init(configuration: Configuration, group: WidgetRelevanceGroup) {
        self.init(_configuracao: configuration, _grupo: group)
    }
}

// MARK: - configuração por intenção de um widget e de um controle

@available(iOS 14.0, macOS 11.0, watchOS 9.0, visionOS 26.0, *)
extension WidgetInfo {
    /// A configuração do widget como App Intent. O mOS só guarda a configuração do Intents (configuration); um
    /// widget configurado por INIntent não tem App Intent, e o WidgetKit devolve nil nesse caso.
    @available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
    public func widgetConfigurationIntent<Intent>(of intentType: Intent.Type = Intent.self) -> Intent?
        where Intent: WidgetConfigurationIntent {
        configuration.flatMap { $0 as Any as? Intent }
    }
}

@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
extension ControlInfo {
    /// A configuração do controle. O ControlInfo do mOS não tem configuração guardada (sem a Central de Controle,
    /// nenhum controle foi configurado pelo usuário); o WidgetKit devolve nil para um controle sem configuração.
    public func configurationIntent<Intent>(of intentType: Intent.Type = Intent.self) -> Intent?
        where Intent: ControlConfigurationIntent {
        let semConfiguracao: Any? = nil
        return semConfiguracao as? Intent
    }
}

// MARK: - valor de um controle configurável

/// Quem fornece o valor de um controle configurável por um ControlConfigurationIntent.
@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
public protocol AppIntentControlValueProvider {
    associatedtype Value
    associatedtype Configuration: ControlConfigurationIntent
    func previewValue(configuration: Self.Configuration) -> Self.Value
    func currentValue(configuration: Self.Configuration) async throws -> Self.Value
}

// MARK: - widgets de relevância (watchOS)

/// Uma entrada de um widget de relevância.
@available(watchOS 26.0, *)
public protocol RelevanceEntry: Sendable {}

/// O que o host diz ao provedor de um widget de relevância: o tamanho e se é prévia.
@available(watchOS 26.0, *)
public struct RelevanceEntriesProviderContext {
    public let displaySize: CGSize
    public let isPreview: Bool

    internal init(displaySize: CGSize, isPreview: Bool) {
        self.displaySize = displaySize
        self.isPreview = isPreview
    }
}

/// Quem fornece as entradas de um widget de relevância, uma por configuração relevante.
@available(watchOS 26.0, *)
public protocol RelevanceEntriesProvider {
    associatedtype Entry: RelevanceEntry
    associatedtype Configuration: WidgetConfigurationIntent
    typealias Context = RelevanceEntriesProviderContext
    func relevance() async -> WidgetRelevance<Self.Configuration>
    func entry(configuration: Self.Configuration, context: Self.Context) async throws -> Self.Entry
    func placeholder(context: Self.Context) -> Self.Entry
}

/// A configuração de um widget de relevância.
@available(watchOS 26.0, *)
@MainActor @preconcurrency
public struct RelevanceConfiguration<Content>: WidgetConfiguration where Content: View {
    internal let _kind: String
    internal let _provedor: Any
    internal let _conteudo: @MainActor (Any) -> Content?

    @MainActor @preconcurrency
    public init<Provider>(kind: String, provider: Provider,
                          @ViewBuilder content: @escaping @MainActor (Provider.Entry) -> Content)
        where Provider: RelevanceEntriesProvider {
        self._kind = kind
        self._provedor = provider
        self._conteudo = { entrada in (entrada as? Provider.Entry).map(content) }
    }

    @MainActor @preconcurrency public var body: some WidgetConfiguration {
        _MOSWidgetConfiguracaoVazia()
    }
}

@available(watchOS 26.0, *)
extension RelevanceConfiguration: @unchecked Sendable {}

/// O construtor da lista de entradas de relevância de uma prévia.
@available(watchOS 26.0, *)
@resultBuilder public struct PreviewRelevanceEntryBuilder<Entry> where Entry: RelevanceEntry {
    public static func buildExpression(_ entry: Entry) -> [Entry] {
        [entry]
    }

    public static func buildPartialBlock(first: [Entry]) -> [Entry] {
        first
    }

    public static func buildPartialBlock(accumulated: [Entry], next: [Entry]) -> [Entry] {
        accumulated + next
    }

    public static func buildArray(_ components: [[Entry]]) -> [Entry] {
        components.flatMap { $0 }
    }
}

// MARK: - prévias de widget (#Preview)

/// o que uma prévia de widget guarda: o widget e de onde vêm as entradas
internal struct _MOSPreviaWidget {
    internal let familia: WidgetFamily?
    internal let widget: Any
    internal let fonte: Any
}

@available(iOS 17.0, macOS 14.0, watchOS 10.0, visionOS 26.0, *)
extension Preview {
    @MainActor
    public init(_ name: String? = nil, as family: WidgetFamily, widget: @escaping () -> some Widget,
                @PreviewTimelineBuilder timeline: @escaping @MainActor () async -> [any TimelineEntry]) {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: family, widget: widget(), fonte: timeline)
        })
    }

    @MainActor
    public init(_ name: String? = nil, as family: WidgetFamily, widget: @escaping () -> some Widget,
                timelineProvider: @escaping () -> some TimelineProvider) {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: family, widget: widget(), fonte: timelineProvider())
        })
    }

    @MainActor
    public init<Provider>(_ name: String? = nil, as family: WidgetFamily, using intent: Provider.Intent,
                          widget: @escaping () -> some Widget, timelineProvider: @escaping () -> Provider)
        where Provider: IntentTimelineProvider {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: family, widget: widget(), fonte: (intent, timelineProvider()))
        })
    }

    @MainActor
    public init<Provider>(_ name: String? = nil, as family: WidgetFamily, using intent: Provider.Intent,
                          widget: @escaping () -> some Widget, timelineProvider: @escaping () -> Provider)
        where Provider: AppIntentTimelineProvider {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: family, widget: widget(), fonte: (intent, timelineProvider()))
        })
    }
}

@available(watchOS 26.0, *)
extension Preview {
    @MainActor
    public init<Entry>(_ name: String? = nil, widget: @escaping () -> some Widget,
                       @PreviewRelevanceEntryBuilder<Entry> relevanceEntries: @escaping @MainActor () async -> [Entry])
        where Entry: RelevanceEntry {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: nil, widget: widget(), fonte: relevanceEntries)
        })
    }

    @MainActor
    public init<Provider>(_ name: String? = nil, widget: @escaping @MainActor () -> some Widget,
                          relevanceProvider: @escaping @MainActor () -> Provider)
        where Provider: RelevanceEntriesProvider {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: nil, widget: widget(), fonte: relevanceProvider())
        })
    }

    @MainActor
    public init<Provider>(_ name: String? = nil, widget: @escaping @MainActor () -> some Widget,
                          relevanceProvider: @escaping @MainActor () -> Provider,
                          relevance: @escaping @MainActor () async -> WidgetRelevance<Provider.Configuration>)
        where Provider: RelevanceEntriesProvider {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: nil, widget: widget(), fonte: (relevanceProvider(), relevance))
        })
    }
}
