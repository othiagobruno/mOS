// mOS — overlay Swift do WidgetKit, onda 8: os valores de apresentação que faltavam (WidgetTexture, WidgetMountingStyle,
// WidgetLocation, LevelOfDetail), a Dynamic Island (DynamicIsland, DynamicIslandMode, as regiões expandidas e o
// construtor), o ActivityPreviewViewKind, o AccessoryWidgetGroup e o estilo dele, os valores de ambiente das
// atividades e os modificadores de WidgetConfiguration que vieram depois (associatedKind, disfavoredLocations,
// supportedMountingStyles, widgetTexture). Assinaturas do WidgetKit.swiftinterface do SDK; código do mOS.
//
// O mOS não tem o host de widgets nem a Dynamic Island: os tipos guardam o que o app declarou, as views desenham o
// conteúdo que o app passou (a região expandida, o grupo acessório) e os valores de ambiente ficam nos valores
// padrão de uma tela sem ilha e sem tela cheia.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import DeveloperToolsSupport

// MARK: - textura, montagem, local e nível de detalhe

/// O material do widget no visionOS (vidro ou papel).
@available(visionOS 26.0, *)
public struct WidgetTexture: Sendable, Hashable {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let glass: WidgetTexture = WidgetTexture(_nome: "glass")
    public static let paper: WidgetTexture = WidgetTexture(_nome: "paper")
}

/// Como o widget fica na parede no visionOS: saliente ou embutido.
@available(iOS 26.0, visionOS 26.0, *)
public struct WidgetMountingStyle: Sendable, Hashable {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let elevated: WidgetMountingStyle = WidgetMountingStyle(_nome: "elevated")
    public static let recessed: WidgetMountingStyle = WidgetMountingStyle(_nome: "recessed")
}

/// Um lugar do sistema onde o widget pode aparecer.
@available(iOS 17.0, watchOS 26.0, *)
public struct WidgetLocation: Sendable, Hashable {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    // no corpo do tipo, não numa extensão: as propriedades estáticas guardadas numa extensão saem sem o descritor de
    // propriedade (o MV que o SDK exporta)
    public static let homeScreen: WidgetLocation = WidgetLocation(_nome: "homeScreen")
    public static let lockScreen: WidgetLocation = WidgetLocation(_nome: "lockScreen")
    public static let standBy: WidgetLocation = WidgetLocation(_nome: "standBy")
    public static let iPhoneWidgetsOnMac: WidgetLocation = WidgetLocation(_nome: "iPhoneWidgetsOnMac")
    public static let watchFace: WidgetLocation = WidgetLocation(_nome: "watchFace")
    public static let smartStack: WidgetLocation = WidgetLocation(_nome: "smartStack")
    public static let carPlay: WidgetLocation = WidgetLocation(_nome: "carPlay")
}

/// Quanto detalhe o widget mostra (o simplificado vale de longe, no visionOS).
@available(iOS 26.0, visionOS 26.0, *)
public struct LevelOfDetail: Equatable {
    internal let _simplificado: Bool

    internal init(_simplificado: Bool) { self._simplificado = _simplificado }

    public static let `default`: LevelOfDetail = LevelOfDetail(_simplificado: false)
    public static let simplified: LevelOfDetail = LevelOfDetail(_simplificado: true)
}

private struct _MOSLevelOfDetailKey: EnvironmentKey {
    static var defaultValue: LevelOfDetail { .default }
}

@available(iOS 26.0, visionOS 26.0, *)
extension EnvironmentValues {
    /// o nível de detalhe pedido pelo host; sem host, o completo
    public var levelOfDetail: LevelOfDetail {
        get { self[_MOSLevelOfDetailKey.self] }
        set { self[_MOSLevelOfDetailKey.self] = newValue }
    }
}

// MARK: - modificadores de WidgetConfiguration

@available(watchOS 26.0, *)
extension WidgetConfiguration {
    /// O tipo do widget de iPhone que este widget de relevância acompanha.
    @MainActor @preconcurrency
    public func associatedKind(_ associatedKind: String?) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "associatedKind", valor: associatedKind)
    }
}

@available(iOS 17.0, watchOS 26.0, *)
extension WidgetConfiguration {
    /// Os lugares em que o widget prefere não aparecer, por família.
    @MainActor @preconcurrency
    public func disfavoredLocations(_ locations: [WidgetLocation], for families: [WidgetFamily]) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "disfavoredLocations", valor: (locations, families))
    }
}

@available(iOS 26.0, visionOS 26.0, *)
extension WidgetConfiguration {
    @MainActor @preconcurrency
    public func supportedMountingStyles(_ styles: [WidgetMountingStyle]) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "supportedMountingStyles", valor: styles)
    }
}

@available(visionOS 26.0, *)
extension WidgetConfiguration {
    @MainActor @preconcurrency
    public func widgetTexture(_ material: WidgetTexture) -> some WidgetConfiguration {
        _MOSWidgetModificada(base: self, atributo: "widgetTexture", valor: material)
    }
}

// MARK: - ambiente das atividades

@available(iOS 16.1, *)
extension EnvironmentValues {
    @usableFromInline
    internal struct ActivityFullScreenKey: EnvironmentKey {
        /// a atividade só fica em tela cheia no host da tela de bloqueio (StandBy); fora dele, não
        @usableFromInline
        internal static var defaultValue: Bool = false
    }

    /// se a Live Activity está em tela cheia
    public var isActivityFullscreen: Bool {
        self[ActivityFullScreenKey.self]
    }
}

extension EnvironmentValues {
    @usableFromInline
    internal struct ShowsActivityBackgroundKey: EnvironmentKey {
        /// o fundo da atividade aparece, a menos que o host o tire
        @usableFromInline
        internal static var defaultValue: Bool = true
    }
}

extension EnvironmentValues {
    /// a ilha só fica estreita num aparelho com Dynamic Island; o mOS não tem ilha, então nunca
    @available(iOS 27.0, *)
    public var isDynamicIslandLimitedInWidth: Bool {
        false
    }
}

// MARK: - Dynamic Island

/// Uma das apresentações da Dynamic Island.
@available(iOS 16.1, *)
public struct DynamicIslandMode: Equatable {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let expanded: DynamicIslandMode = DynamicIslandMode(_nome: "expanded")
    public static let compactLeading: DynamicIslandMode = DynamicIslandMode(_nome: "compactLeading")
    public static let compactTrailing: DynamicIslandMode = DynamicIslandMode(_nome: "compactTrailing")
    public static let minimal: DynamicIslandMode = DynamicIslandMode(_nome: "minimal")
}

/// Onde fica a região expandida quando o conteúdo é largo demais.
@available(iOS 16.1, *)
public struct DynamicIslandExpandedRegionVerticalPlacement: Equatable {
    internal let _abaixo: Bool

    internal init(_abaixo: Bool) { self._abaixo = _abaixo }

    public static let `default`: DynamicIslandExpandedRegionVerticalPlacement =
        DynamicIslandExpandedRegionVerticalPlacement(_abaixo: false)
    public static let belowIfTooWide: DynamicIslandExpandedRegionVerticalPlacement =
        DynamicIslandExpandedRegionVerticalPlacement(_abaixo: true)
}

/// A posição de uma região da apresentação expandida.
@available(iOS 16.1, *)
public struct DynamicIslandExpandedRegionPosition {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let leading: DynamicIslandExpandedRegionPosition = DynamicIslandExpandedRegionPosition(_nome: "leading")
    public static let trailing: DynamicIslandExpandedRegionPosition = DynamicIslandExpandedRegionPosition(_nome: "trailing")
    public static let center: DynamicIslandExpandedRegionPosition = DynamicIslandExpandedRegionPosition(_nome: "center")
    public static let bottom: DynamicIslandExpandedRegionPosition = DynamicIslandExpandedRegionPosition(_nome: "bottom")
}

/// Uma região da apresentação expandida: a posição, a prioridade e o conteúdo.
@available(iOS 16.1, *)
public struct DynamicIslandExpandedRegion<Content> where Content: View {
    internal let _posicao: DynamicIslandExpandedRegionPosition
    internal let _prioridade: Double
    internal let _conteudo: Content
    internal var _margens: (Edge.Set, Double)?

    public init(_ position: DynamicIslandExpandedRegionPosition, priority: Double = 0,
                @ViewBuilder content: () -> Content) {
        self._posicao = position
        self._prioridade = priority
        self._conteudo = content()
        self._margens = nil
    }

    /// o conteúdo da região, com a margem pedida (sem margem pedida, a margem padrão do contêiner)
    public var _viewRepresentation: some View {
        _conteudo
            .padding(_margens?.0 ?? [], CGFloat(_margens?.1 ?? 0))
            .layoutPriority(_prioridade)
    }

    public func contentMargins(_ edges: Edge.Set = .all, _ length: Double) -> DynamicIslandExpandedRegion<Content> {
        var r = self
        r._margens = (edges, length)
        return r
    }
}

/// O conteúdo da apresentação expandida, montado pelo DynamicIslandExpandedContentBuilder.
@available(iOS 16.1, *)
public struct DynamicIslandExpandedContent<Content> where Content: View {
    @usableFromInline
    internal var content: Content

    @usableFromInline
    internal init(@ViewBuilder content: () -> Content) {
        self.content = content()
    }
}

/// O construtor das regiões da apresentação expandida.
@available(iOS 16.1, *)
@resultBuilder public struct DynamicIslandExpandedContentBuilder {
    @_alwaysEmitIntoClient
    public static func buildPartialBlock<C>(first: DynamicIslandExpandedRegion<C>)
        -> DynamicIslandExpandedContent<some View> where C: View {
        DynamicIslandExpandedContent { first._viewRepresentation }
    }

    @_alwaysEmitIntoClient
    public static func buildPartialBlock<C>(first: DynamicIslandExpandedContent<C>)
        -> DynamicIslandExpandedContent<some View> where C: View {
        first
    }

    @_alwaysEmitIntoClient
    public static func buildPartialBlock<C0, C1>(accumulated: DynamicIslandExpandedContent<C0>,
                                                 next: DynamicIslandExpandedRegion<C1>)
        -> DynamicIslandExpandedContent<some View> where C0: View, C1: View {
        DynamicIslandExpandedContent {
            accumulated.content
            next._viewRepresentation
        }
    }

    @_alwaysEmitIntoClient
    public static func buildPartialBlock<C0, C1>(accumulated: DynamicIslandExpandedContent<C0>,
                                                 next: DynamicIslandExpandedContent<C1>)
        -> DynamicIslandExpandedContent<some View> where C0: View, C1: View {
        DynamicIslandExpandedContent {
            accumulated.content
            next.content
        }
    }
}

/// As quatro apresentações de uma Live Activity na Dynamic Island.
@available(iOS 16.1, *)
public struct DynamicIsland {
    internal let _expandida: () -> AnyView
    internal let _compactaInicio: () -> AnyView
    internal let _compactaFim: () -> AnyView
    internal let _minima: () -> AnyView
    internal var _url: URL?
    internal var _contorno: Color?
    internal var _margens: [(DynamicIslandMode, Edge.Set, Double)]

    public init<Expanded, CompactLeading, CompactTrailing, Minimal>(
        @DynamicIslandExpandedContentBuilder expanded: @escaping () -> DynamicIslandExpandedContent<Expanded>,
        @ViewBuilder compactLeading: @escaping () -> CompactLeading,
        @ViewBuilder compactTrailing: @escaping () -> CompactTrailing,
        @ViewBuilder minimal: @escaping () -> Minimal)
        where Expanded: View, CompactLeading: View, CompactTrailing: View, Minimal: View {
        self._expandida = { AnyView(expanded().content) }
        self._compactaInicio = { AnyView(compactLeading()) }
        self._compactaFim = { AnyView(compactTrailing()) }
        self._minima = { AnyView(minimal()) }
        self._url = nil
        self._contorno = nil
        self._margens = []
    }

    /// o endereço que o host abre quando o usuário toca na ilha
    public func widgetURL(_ url: URL?) -> DynamicIsland {
        var r = self
        r._url = url
        return r
    }

    /// a cor do contorno da ilha
    public func keylineTint(_ color: Color?) -> DynamicIsland {
        var r = self
        r._contorno = color
        return r
    }

    /// a margem de uma das apresentações; a última pedida para o mesmo modo vale
    public func contentMargins(_ edges: Edge.Set = .all, _ length: Double, for mode: DynamicIslandMode) -> DynamicIsland {
        var r = self
        r._margens.removeAll { $0.0 == mode }
        r._margens.append((mode, edges, length))
        return r
    }
}

@available(iOS 16.1, *)
extension View {
    /// Onde a região expandida fica quando é larga demais; só o host da ilha lê.
    @MainActor @preconcurrency
    public func dynamicIsland(verticalPlacement: DynamicIslandExpandedRegionVerticalPlacement) -> some View {
        environment(\._mosPosicaoVerticalIlha, verticalPlacement)
    }
}

private struct _MOSPosicaoVerticalIlhaKey: EnvironmentKey {
    static var defaultValue: DynamicIslandExpandedRegionVerticalPlacement { .default }
}

extension EnvironmentValues {
    fileprivate var _mosPosicaoVerticalIlha: DynamicIslandExpandedRegionVerticalPlacement {
        get { self[_MOSPosicaoVerticalIlhaKey.self] }
        set { self[_MOSPosicaoVerticalIlhaKey.self] = newValue }
    }
}

// MARK: - tipo da prévia de uma atividade

/// Qual apresentação de uma Live Activity a prévia mostra.
@available(iOS 16.2, *)
@preconcurrency public enum ActivityPreviewViewKind: Sendable {
    case content
    case dynamicIsland(ActivityPreviewViewKind.DynamicIslandPreviewViewState)

    @preconcurrency public enum DynamicIslandPreviewViewState: Sendable {
        case compact
        case minimal
        case expanded
    }
}

@available(iOS 16.2, *)
extension ActivityPreviewViewKind.DynamicIslandPreviewViewState: Equatable {}

@available(iOS 16.2, *)
extension ActivityPreviewViewKind.DynamicIslandPreviewViewState: Hashable {}

// MARK: - AccessoryWidgetGroup

/// O estilo de um grupo de widgets acessórios (a forma de cada item).
@available(watchOS 11.0, *)
public struct AccessoryWidgetGroupStyle {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let circular: AccessoryWidgetGroupStyle = AccessoryWidgetGroupStyle(_nome: "circular")
    public static let roundedSquare: AccessoryWidgetGroupStyle = AccessoryWidgetGroupStyle(_nome: "roundedSquare")
    public static let automatic: AccessoryWidgetGroupStyle = AccessoryWidgetGroupStyle(_nome: "automatic")
}

private struct _MOSAccessoryWidgetGroupStyleKey: EnvironmentKey {
    static var defaultValue: AccessoryWidgetGroupStyle { .automatic }
}

extension EnvironmentValues {
    fileprivate var _mosEstiloGrupoAcessorio: AccessoryWidgetGroupStyle {
        get { self[_MOSAccessoryWidgetGroupStyleKey.self] }
        set { self[_MOSAccessoryWidgetGroupStyleKey.self] = newValue }
    }
}

@available(watchOS 11.0, *)
extension View {
    @MainActor @preconcurrency
    public func accessoryWidgetGroupStyle(_ style: AccessoryWidgetGroupStyle = .automatic) -> some View {
        environment(\._mosEstiloGrupoAcessorio, style)
    }
}

/// Um grupo de até três itens num widget acessório retangular, com um título em cima.
@available(watchOS 11.0, *)
@MainActor @preconcurrency
public struct AccessoryWidgetGroup<Label, Content>: View where Label: View, Content: View {
    internal let _titulo: Label
    internal let _conteudo: Content

    @MainActor @preconcurrency public var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            _titulo
                .font(.headline)
            HStack(spacing: 4) {
                _conteudo
            }
        }
    }
}

@available(watchOS 11.0, *)
extension AccessoryWidgetGroup: Sendable {}

@available(watchOS 11.0, *)
extension AccessoryWidgetGroup {
    @MainActor @preconcurrency
    public init(@ViewBuilder label: () -> Label, @ViewBuilder content: () -> Content) {
        self._titulo = label()
        self._conteudo = content()
    }
}

@available(watchOS 11.0, *)
extension AccessoryWidgetGroup where Label == Text {
    @MainActor @preconcurrency
    public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: () -> Content) {
        self.init(label: { Text(titleKey) }, content: content)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient @MainActor @preconcurrency
    public init(_ titleResource: LocalizedStringResource, @ViewBuilder content: () -> Content) {
        self.init(label: { Text(titleResource) }, content: content)
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ title: some StringProtocol, @ViewBuilder content: () -> Content) {
        self.init(label: { Text(title) }, content: content)
    }
}

@available(watchOS 11.0, *)
extension AccessoryWidgetGroup where Label == OpenSwiftUI.Label<Text, Image> {
    @MainActor @preconcurrency
    public init(_ titleKey: LocalizedStringKey, systemImage: String, @ViewBuilder content: () -> Content) {
        self.init(label: { OpenSwiftUI.Label { Text(titleKey) } icon: { Image(systemName: systemImage) } },
                  content: content)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient @MainActor @preconcurrency
    public init(_ titleResource: LocalizedStringResource, systemImage: String, @ViewBuilder content: () -> Content) {
        self.init(label: { OpenSwiftUI.Label { Text(titleResource) } icon: { Image(systemName: systemImage) } },
                  content: content)
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ titleKey: some StringProtocol, systemImage: String, @ViewBuilder content: () -> Content) {
        self.init(label: { OpenSwiftUI.Label { Text(titleKey) } icon: { Image(systemName: systemImage) } },
                  content: content)
    }
}

@available(watchOS 11.0, *)
extension AccessoryWidgetGroup where Label == OpenSwiftUI.Label<Text, Image> {
    @MainActor @preconcurrency
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, @ViewBuilder content: () -> Content) {
        self.init(label: { OpenSwiftUI.Label { Text(titleKey) } icon: { Image(image) } }, content: content)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient @MainActor @preconcurrency
    public init(_ titleResource: LocalizedStringResource, image: ImageResource, @ViewBuilder content: () -> Content) {
        self.init(label: { OpenSwiftUI.Label { Text(titleResource) } icon: { Image(image) } }, content: content)
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ title: some StringProtocol, image: ImageResource, @ViewBuilder content: () -> Content) {
        self.init(label: { OpenSwiftUI.Label { Text(title) } icon: { Image(image) } }, content: content)
    }
}
