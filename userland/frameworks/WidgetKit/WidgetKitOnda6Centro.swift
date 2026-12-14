// mOS — overlay Swift do WidgetKit: as famílias (WidgetFamily, ActivityFamily), a central de widgets (WidgetCenter,
// WidgetInfo, WidgetPushInfo, WidgetPushHandler), a central de controles (ControlCenter, ControlInfo,
// ControlPushInfo, ControlPushHandler, ControlValueProvider) e os estilos de apresentação (WidgetRenderingMode,
// WidgetAccentedRenderingMode). Assinaturas do WidgetKit.swiftinterface do SDK; código do mOS.
//
// Como num Mac em que o usuário não pôs nenhum widget nem controle: o mOS não tem a mesa de widgets nem a Central
// de Controle, então as consultas de configurações devolvem listas vazias, não há token de push (não há APNs) e os
// pedidos de recarga não têm linha do tempo a refazer.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"

// MARK: - WidgetFamily

/// O tamanho e o formato de um widget.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
@preconcurrency public enum WidgetFamily: Int, RawRepresentable, CustomDebugStringConvertible,
    CustomStringConvertible, Sendable {
    // os valores brutos seguem a ordem da declaração (os do WidgetKit da Apple não foram conferidos)
    case systemSmall
    case systemMedium
    case systemLarge
    case systemExtraLarge
    case systemExtraLargePortrait
    case accessoryCorner
    case accessoryCircular
    case accessoryRectangular
    case accessoryInline

    public var description: String {
        switch self {
        case .systemSmall: return "systemSmall"
        case .systemMedium: return "systemMedium"
        case .systemLarge: return "systemLarge"
        case .systemExtraLarge: return "systemExtraLarge"
        case .systemExtraLargePortrait: return "systemExtraLargePortrait"
        case .accessoryCorner: return "accessoryCorner"
        case .accessoryCircular: return "accessoryCircular"
        case .accessoryRectangular: return "accessoryRectangular"
        case .accessoryInline: return "accessoryInline"
        }
    }

    public var debugDescription: String { "WidgetFamily.\(description)" }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetFamily: Hashable {}

// MARK: - ActivityFamily

/// O tamanho de uma Live Activity.
@available(iOS 18.0, macOS 26.0, *)
public enum ActivityFamily: Equatable {
    case small
    case medium
}

@available(iOS 18.0, macOS 26.0, *)
extension ActivityFamily: Codable, CustomStringConvertible, RawRepresentable {
    public typealias RawValue = Int

    public init?(rawValue: Int) {
        switch rawValue {
        case 0: self = .small
        case 1: self = .medium
        default: return nil
        }
    }

    public var rawValue: Int {
        switch self {
        case .small: return 0
        case .medium: return 1
        }
    }

    public var description: String {
        switch self {
        case .small: return "small"
        case .medium: return "medium"
        }
    }
}

@available(iOS 18.0, macOS 26.0, *)
extension ActivityFamily: Hashable {}

// MARK: - push

/// O token de push dos widgets do app.
@available(iOS 26.0, macOS 26.0, visionOS 26.0, watchOS 26.0, *)
public struct WidgetPushInfo: Sendable {
    public let token: Data

    internal init(token: Data) { self.token = token }
}

/// Quem recebe a troca do token de push dos widgets.
@available(iOS 26.0, macOS 26.0, visionOS 26.0, watchOS 26.0, *)
public protocol WidgetPushHandler {
    init()
    func pushTokenDidChange(_ pushInfo: WidgetPushInfo, widgets: [WidgetInfo])
}

// MARK: - WidgetInfo

/// Um widget que o usuário pôs na tela: o tipo, a família e a configuração.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
@preconcurrency public struct WidgetInfo: @unchecked Sendable {
    public let configuration: INIntent?
    public let family: WidgetFamily
    public let kind: String

    internal init(configuration: INIntent?, family: WidgetFamily, kind: String) {
        self.configuration = configuration
        self.family = family
        self.kind = kind
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetInfo: Identifiable, Hashable, Equatable {
    public var id: WidgetInfo { self }

    public static func == (a: WidgetInfo, b: WidgetInfo) -> Bool {
        a.kind == b.kind && a.family == b.family && a.configuration === b.configuration
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(kind)
        hasher.combine(family)
        if let c = configuration { hasher.combine(ObjectIdentifier(c)) }
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, *)
extension WidgetInfo: CustomDebugStringConvertible {
    public var debugDescription: String {
        "WidgetInfo(kind: \(kind), family: \(family.description), configuration: \(configuration == nil ? "nil" : "INIntent"))"
    }
}

// MARK: - WidgetCenter

/// A central dos widgets do app: as configurações em uso e os pedidos de recarga.
@available(iOS 14.0, macOS 11.0, watchOS 9.0, visionOS 26.0, *)
public class WidgetCenter {
    public static let shared: WidgetCenter = WidgetCenter(_mosInterno: ())

    internal init(_mosInterno: ()) {}

    /// As chaves do userInfo da NSUserActivity com que o sistema abre o app a partir de um widget.
    public struct UserInfoKey {
        // os mesmos textos das constantes do WidgetKit (userland/libsystem/widgetkit_chaves_sdk.c)
        public static let kind: String = "WGWidgetUserInfoKeyKind"
        public static let family: String = "WGWidgetUserInfoKeyFamily"
        public static let activityID: String = "WGWidgetUserInfoKeyActivityID"
    }

    /// As recomendações vêm do IntentTimelineProvider quando o host as pede de novo, o mesmo caminho de uma recarga
    /// de todos os widgets em uso (nenhum no mOS).
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    public func invalidateConfigurationRecommendations() {
        _mosPedirRecarga(nil)
    }

    /// As configurações em uso: nenhuma, porque o mOS não tem onde pôr widgets.
    @preconcurrency
    public func getCurrentConfigurations(_ completion: @escaping @Sendable (Result<[WidgetInfo], any Error>) -> Void) {
        completion(.success(_mosConfiguracoes()))
    }

    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    public func currentConfigurations() async throws -> [WidgetInfo] {
        _mosConfiguracoes()
    }

    /// Recarrega a linha do tempo dos widgets do tipo: sem widgets em uso, não há linha do tempo a refazer.
    public func reloadTimelines(ofKind kind: String) {
        _mosPedirRecarga(kind)
    }

    public func reloadAllTimelines() {
        _mosPedirRecarga(nil)
    }

    /// os widgets em uso; o mOS não tem a mesa de widgets, então a lista é sempre vazia
    internal func _mosConfiguracoes() -> [WidgetInfo] { [] }

    /// um pedido de recarga só faz sentido para widgets em uso (_mosConfiguracoes); sem nenhum, nada a pedir
    internal func _mosPedirRecarga(_ kind: String?) {
        for w in _mosConfiguracoes() where kind == nil || w.kind == kind {
            _ = w
        }
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, visionOS 26.0, *)
extension WidgetCenter {
    @available(iOS 18.0, macOS 15.0, watchOS 11.0, visionOS 26.0, *)
    public func invalidateRelevance(ofKind kind: String) {
        _mosPedirRecarga(kind)
    }
}

@available(iOS 14.0, macOS 11.0, watchOS 9.0, visionOS 26.0, *)
extension WidgetCenter {
    /// sem APNs no mOS não há token de push
    @available(iOS 26.0, macOS 26.0, visionOS 26.0, watchOS 26.0, *)
    public var currentPushInfo: WidgetPushInfo? {
        get async { nil }
    }
}

// MARK: - controles

/// O token de push de um controle.
@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
public struct ControlPushInfo {
    public let token: Data

    internal init(token: Data) { self.token = token }
}

/// Quem recebe a troca dos tokens de push dos controles.
@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
public protocol ControlPushHandler {
    init()
    func pushTokensDidChange(controls: [ControlInfo])
}

/// Quem fornece o valor de um controle (o estado de um interruptor, por exemplo).
@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
public protocol ControlValueProvider {
    associatedtype Value
    var previewValue: Self.Value { get }
    func currentValue() async throws -> Self.Value
}

/// Um controle que o usuário pôs na Central de Controle.
@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
public struct ControlInfo {
    public let kind: String
    public var pushInfo: ControlPushInfo?

    internal init(kind: String, pushInfo: ControlPushInfo?) {
        self.kind = kind
        self.pushInfo = pushInfo
    }
}

@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
extension ControlInfo: Identifiable, Hashable, Equatable {
    public var id: String { kind }

    public static func == (lhs: ControlInfo, rhs: ControlInfo) -> Bool {
        lhs.kind == rhs.kind && lhs.pushInfo?.token == rhs.pushInfo?.token
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(kind)
        hasher.combine(pushInfo?.token)
    }
}

/// A central dos controles do app.
@available(iOS 18.0, macOS 26.0, watchOS 26.0, *)
public class ControlCenter {
    public static let shared: ControlCenter = ControlCenter(_mosInterno: ())

    internal init(_mosInterno: ()) {}

    /// os controles em uso; o mOS não tem a Central de Controle, então a lista é sempre vazia
    public func currentControls() async throws -> [ControlInfo] {
        _mosControles()
    }

    public func reloadControls(ofKind kind: String) {
        _mosPedirRecarga(kind)
    }

    public func reloadAllControls() {
        _mosPedirRecarga(nil)
    }

    internal func _mosControles() -> [ControlInfo] { [] }

    /// recarregar só vale para controles em uso (_mosControles); sem nenhum, nada a pedir
    internal func _mosPedirRecarga(_ kind: String?) {
        for c in _mosControles() where kind == nil || c.kind == kind {
            _ = c
        }
    }
}

// MARK: - modos de apresentação

/// Como o sistema desenha o widget: em cores, com a cor de destaque ou vibrante.
@available(iOS 16.0, watchOS 9.0, macOS 13.0, visionOS 26.0, *)
public struct WidgetRenderingMode: Equatable, CustomStringConvertible {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let fullColor: WidgetRenderingMode = WidgetRenderingMode(_nome: "fullColor")
    public static let accented: WidgetRenderingMode = WidgetRenderingMode(_nome: "accented")
    public static let vibrant: WidgetRenderingMode = WidgetRenderingMode(_nome: "vibrant")

    public var description: String { _nome }
}

/// Como uma imagem aparece quando o widget é desenhado com a cor de destaque.
@available(iOS 18.0, watchOS 11.0, macOS 15.0, visionOS 26.0, *)
public struct WidgetAccentedRenderingMode: Hashable {
    internal let _nome: String

    internal init(_nome: String) { self._nome = _nome }

    public static let accented: WidgetAccentedRenderingMode = WidgetAccentedRenderingMode(_nome: "accented")
    public static let desaturated: WidgetAccentedRenderingMode = WidgetAccentedRenderingMode(_nome: "desaturated")
    public static let accentedDesaturated: WidgetAccentedRenderingMode =
        WidgetAccentedRenderingMode(_nome: "accentedDesaturated")
    public static let fullColor: WidgetAccentedRenderingMode = WidgetAccentedRenderingMode(_nome: "fullColor")
}
