// mOS — overlay Swift do WidgetKit: a linha do tempo de um widget (TimelineEntry, Timeline, TimelineReloadPolicy,
// TimelineProviderContext, TimelineProvider e IntentTimelineProvider), a relevância (TimelineEntryRelevance,
// WidgetRelevance, WidgetRelevanceAttribute, WidgetRelevanceGroup) e a IntentRecommendation. Assinaturas do
// WidgetKit.swiftinterface do SDK; código do mOS. O resto está em WidgetKitOnda6Centro.swift (famílias, central de
// widgets e de controles, estilos) e WidgetKitOnda6Config.swift (configurações, modificadores, ambiente e prévias).
//
// O mOS não tem o processo que hospeda widgets (o chronod do macOS) nem a central de widgets: o app declara os
// widgets, os provedores e as entradas, e esses tipos funcionam como valores, mas nenhum host pede linhas do tempo.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - relevância de uma entrada

/// O quanto uma entrada da linha do tempo é relevante, para a pilha inteligente escolher o widget.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public struct TimelineEntryRelevance: Codable, Hashable {
    public var score: Float
    public var duration: TimeInterval

    public init(score: Float, duration: TimeInterval = 0.0) {
        self.score = score
        self.duration = duration
    }
}

// MARK: - entrada e linha do tempo

/// Um momento da linha do tempo de um widget.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public protocol TimelineEntry {
    var date: Date { get }
    var relevance: TimelineEntryRelevance? { get }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension TimelineEntry {
    /// sem relevância declarada, a entrada não pede destaque
    public var relevance: TimelineEntryRelevance? { nil }
}

/// Quando o WidgetKit pede uma linha do tempo nova.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public struct TimelineReloadPolicy: Equatable {
    internal enum _Tipo: Equatable {
        case noFim
        case nunca
        case depois(Date)
    }

    internal let _tipo: _Tipo

    internal init(_tipo: _Tipo) { self._tipo = _tipo }

    /// depois da última entrada
    public static let atEnd: TimelineReloadPolicy = TimelineReloadPolicy(_tipo: .noFim)
    /// só quando o app pedir (WidgetCenter.reloadTimelines)
    public static let never: TimelineReloadPolicy = TimelineReloadPolicy(_tipo: .nunca)

    /// depois da data
    public static func after(_ date: Date) -> TimelineReloadPolicy {
        TimelineReloadPolicy(_tipo: .depois(date))
    }
}

/// As entradas de um widget e quando pedir as próximas.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public struct Timeline<EntryType> where EntryType: TimelineEntry {
    public let entries: [EntryType]
    public let policy: TimelineReloadPolicy

    public init(entries: [EntryType], policy: TimelineReloadPolicy) {
        self.entries = entries
        self.policy = policy
    }
}

// MARK: - contexto do provedor

/// O que o host diz ao provedor ao pedir entradas: família, tamanho, se é prévia e as variantes de ambiente.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public struct TimelineProviderContext {
    /// Os valores de ambiente em que o widget pode aparecer (por exemplo, os esquemas de cor).
    @dynamicMemberLookup public struct EnvironmentVariants {
        /// os valores de cada caminho de EnvironmentValues que o host informou
        internal var _valores: [AnyKeyPath: Any]

        internal init(_valores: [AnyKeyPath: Any] = [:]) { self._valores = _valores }

        public subscript<T>(dynamicMember keyPath: WritableKeyPath<EnvironmentValues, T>) -> [T]? {
            _valores[keyPath] as? [T]
        }

        public subscript<T>(keyPath: WritableKeyPath<EnvironmentValues, T>) -> [T]? {
            _valores[keyPath] as? [T]
        }
    }

    public let environmentVariants: TimelineProviderContext.EnvironmentVariants
    public let family: WidgetFamily
    public let isPreview: Bool
    public let displaySize: CGSize

    internal init(environmentVariants: TimelineProviderContext.EnvironmentVariants, family: WidgetFamily,
                  isPreview: Bool, displaySize: CGSize) {
        self.environmentVariants = environmentVariants
        self.family = family
        self.isPreview = isPreview
        self.displaySize = displaySize
    }
}

// MARK: - relevância do widget

/// Um grupo de relevância: widgets do mesmo grupo não aparecem juntos na pilha inteligente.
@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
public struct WidgetRelevanceGroup {
    internal enum _Tipo: Hashable {
        case nomeado(String)
        case semGrupo
        case automatico
    }

    internal let _tipo: _Tipo

    internal init(_tipo: _Tipo) { self._tipo = _tipo }
}

@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
extension WidgetRelevanceGroup {
    public static func named(_ name: String) -> WidgetRelevanceGroup {
        WidgetRelevanceGroup(_tipo: .nomeado(name))
    }

    public static let ungrouped: WidgetRelevanceGroup = WidgetRelevanceGroup(_tipo: .semGrupo)
    public static let automatic: WidgetRelevanceGroup = WidgetRelevanceGroup(_tipo: .automatico)
}

/// Um motivo de relevância de um widget (com a configuração, quando o widget é configurável).
@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
public struct WidgetRelevanceAttribute<Configuration> {
    internal let _configuracao: Configuration?
    internal let _grupo: WidgetRelevanceGroup?

    internal init(_configuracao: Configuration?, _grupo: WidgetRelevanceGroup?) {
        self._configuracao = _configuracao
        self._grupo = _grupo
    }
}

@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
extension WidgetRelevanceAttribute where Configuration == () {
    public init(group: WidgetRelevanceGroup) {
        self.init(_configuracao: nil, _grupo: group)
    }
}

@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
extension WidgetRelevanceAttribute where Configuration: INIntent {
    public init(configuration: Configuration, group: WidgetRelevanceGroup) {
        self.init(_configuracao: configuration, _grupo: group)
    }
}

/// A relevância de um widget: a lista de motivos que o provedor devolve.
@available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
public struct WidgetRelevance<Configuration> {
    internal let _atributos: [WidgetRelevanceAttribute<Configuration>]

    public init(_ attributes: [WidgetRelevanceAttribute<Configuration>]) {
        self._atributos = attributes
    }
}

// MARK: - provedores

/// Quem fornece as entradas de um widget sem configuração.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public protocol TimelineProvider {
    associatedtype Entry: TimelineEntry
    typealias Context = TimelineProviderContext
    func placeholder(in context: Self.Context) -> Self.Entry
    @preconcurrency func getSnapshot(in context: Self.Context, completion: @escaping @Sendable (Self.Entry) -> Void)
    @preconcurrency func getTimeline(in context: Self.Context,
                                     completion: @escaping @Sendable (Timeline<Self.Entry>) -> Void)
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    func relevance() async -> WidgetRelevance<Void>
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension TimelineProvider {
    /// sem relevância declarada: nenhum motivo
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    public func relevance() async -> WidgetRelevance<Void> {
        WidgetRelevance<Void>([])
    }
}

/// Uma configuração sugerida de um widget configurável por intenção.
@available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
public struct IntentRecommendation<T> where T: INIntent {
    internal let _intencao: T
    internal let _descricao: Text

    public init(intent: T, description: Text) {
        self._intencao = intent
        self._descricao = description
    }

    public init(intent: T, description: LocalizedStringKey) {
        self.init(intent: intent, description: Text(description))
    }

    @_disfavoredOverload
    public init<S>(intent: T, description: S) where S: StringProtocol {
        self.init(intent: intent, description: Text(description))
    }
}

/// Quem fornece as entradas de um widget configurável por uma intenção do Intents.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
public protocol IntentTimelineProvider {
    associatedtype Entry: TimelineEntry
    associatedtype Intent: INIntent
    typealias Context = TimelineProviderContext
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    func recommendations() -> [IntentRecommendation<Self.Intent>]
    func placeholder(in context: Self.Context) -> Self.Entry
    @preconcurrency func getSnapshot(for configuration: Self.Intent, in context: Self.Context,
                                     completion: @escaping @Sendable (Self.Entry) -> Void)
    @preconcurrency func getTimeline(for configuration: Self.Intent, in context: Self.Context,
                                     completion: @escaping @Sendable (Timeline<Self.Entry>) -> Void)
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    func relevance() async -> WidgetRelevance<Self.Intent>
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension IntentTimelineProvider {
    /// sem recomendações: o usuário configura o widget à mão
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    public func recommendations() -> [IntentRecommendation<Self.Intent>] { [] }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension IntentTimelineProvider {
    /// sem relevância declarada: nenhum motivo
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    public func relevance() async -> WidgetRelevance<Self.Intent> {
        WidgetRelevance<Self.Intent>([])
    }
}
