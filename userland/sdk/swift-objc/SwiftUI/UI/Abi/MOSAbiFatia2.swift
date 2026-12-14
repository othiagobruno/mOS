// ABI da fatia 2 (módulo de UI): tipos de valor da API pública do SwiftUI que faltavam no mOS. Os nomes e as
// assinaturas seguem o swiftinterface do MacOSX.sdk; os corpos são do mOS. Cada `static var` computado gera o
// getter (`vgZ`) e o descritor de propriedade (`vpZMV`) que o app compilado com o SDK real procura no link.
public import Foundation

// MARK: - Comportamentos de cena, janela e barra de ferramentas

/// Se a cena se apresenta sozinha quando o app abre.
@available(macOS 15.0, *)
public struct SceneLaunchBehavior: Sendable {
    let valor: UInt8
    public static var automatic: SceneLaunchBehavior { SceneLaunchBehavior(valor: 0) }
    public static var presented: SceneLaunchBehavior { SceneLaunchBehavior(valor: 1) }
    public static var suppressed: SceneLaunchBehavior { SceneLaunchBehavior(valor: 2) }
}

/// Se uma interação de janela (arrastar, redimensionar, minimizar...) fica ligada.
@available(macOS 15.0, *)
public struct WindowInteractionBehavior: Sendable {
    let valor: UInt8
    public static var automatic: WindowInteractionBehavior { WindowInteractionBehavior(valor: 0) }
    public static var enabled: WindowInteractionBehavior { WindowInteractionBehavior(valor: 1) }
    public static var disabled: WindowInteractionBehavior { WindowInteractionBehavior(valor: 2) }
}

/// Quando a barra de ferramentas encolhe com a rolagem. No Mac só `automatic` vale, e a barra não encolhe.
@available(macOS 26.0, *)
public struct ToolbarMinimizationBehavior: Hashable, Sendable {
    let valor: UInt8
    public static var automatic: ToolbarMinimizationBehavior { ToolbarMinimizationBehavior(valor: 0) }
    public static var onScrollDown: ToolbarMinimizationBehavior { ToolbarMinimizationBehavior(valor: 1) }
    public static var onScrollUp: ToolbarMinimizationBehavior { ToolbarMinimizationBehavior(valor: 2) }
    public static var never: ToolbarMinimizationBehavior { ToolbarMinimizationBehavior(valor: 3) }
    public static func == (a: ToolbarMinimizationBehavior, b: ToolbarMinimizationBehavior) -> Bool { a.valor == b.valor }
    public func hash(into hasher: inout Hasher) { hasher.combine(valor) }
}

/// Alinhamento do título na barra de ferramentas.
@available(macOS 26.0, *)
public struct ToolbarTitleAlignment: Hashable, Sendable {
    let valor: UInt8
    public static var automatic: ToolbarTitleAlignment { ToolbarTitleAlignment(valor: 0) }
    public static var leading: ToolbarTitleAlignment { ToolbarTitleAlignment(valor: 1) }
    public static var center: ToolbarTitleAlignment { ToolbarTitleAlignment(valor: 2) }
    public static func == (a: ToolbarTitleAlignment, b: ToolbarTitleAlignment) -> Bool { a.valor == b.valor }
    public func hash(into hasher: inout Hasher) { hasher.combine(valor) }
}

// MARK: - Apresentações

/// Se o conteúdo atrás de uma folha continua clicável, e até qual altura dela.
@available(macOS 13.3, *)
public struct PresentationBackgroundInteraction: Sendable {
    enum Tipo: Sendable { case automatico, ligado, desligado }
    let tipo: Tipo
    /// A altura até onde o fundo fica clicável (nil: qualquer altura).
    let ate: PresentationDetent?
    public static var automatic: PresentationBackgroundInteraction { .init(tipo: .automatico, ate: nil) }
    public static var enabled: PresentationBackgroundInteraction { .init(tipo: .ligado, ate: nil) }
    public static func enabled(upThrough detent: PresentationDetent) -> PresentationBackgroundInteraction {
        .init(tipo: .ligado, ate: detent)
    }
    public static var disabled: PresentationBackgroundInteraction { .init(tipo: .desligado, ate: nil) }
}

/// O que um gesto de arrastar dentro de uma folha faz primeiro: redimensionar a folha ou rolar o conteúdo.
@available(macOS 13.3, *)
public struct PresentationContentInteraction: Equatable, Sendable {
    let valor: UInt8
    public static var automatic: PresentationContentInteraction { PresentationContentInteraction(valor: 0) }
    public static var resizes: PresentationContentInteraction { PresentationContentInteraction(valor: 1) }
    public static var scrolls: PresentationContentInteraction { PresentationContentInteraction(valor: 2) }
    public static func == (a: PresentationContentInteraction, b: PresentationContentInteraction) -> Bool { a.valor == b.valor }
}

// MARK: - Texto

/// Comportamento do ditado num campo de texto. Não existe no Mac: o tipo está aqui para o nome resolver.
@available(macOS, unavailable)
public struct TextInputDictationBehavior: Equatable, Sendable {
    let valor: UInt8
    public static var automatic: TextInputDictationBehavior { TextInputDictationBehavior(valor: 0) }
    public static var preventDictation: TextInputDictationBehavior { TextInputDictationBehavior(valor: 1) }
    public static func == (a: TextInputDictationBehavior, b: TextInputDictationBehavior) -> Bool { a.valor == b.valor }
}

/// De que lado de uma quebra de linha fica o cursor numa seleção vazia.
@available(macOS 15.0, *)
public enum TextSelectionAffinity: Equatable, Hashable {
    case automatic
    case upstream
    case downstream
}

@available(macOS 26.0, *)
extension TextSelectionAffinity: Sendable {}

// MARK: - Redimensionamento de janela

/// Para que lado um quadro pode crescer ou encolher quando a janela é redimensionada.
@available(macOS 15.0, *)
@frozen public enum FrameResizeDirection: Int8, CaseIterable {
    case inward
    case outward

    @frozen public struct Set: OptionSet, Equatable, Hashable {
        public typealias Element = FrameResizeDirection.Set
        public let rawValue: Int8
        public init(rawValue: Int8) { self.rawValue = rawValue }
        public static var inward: FrameResizeDirection.Set { Set(rawValue: 1 << FrameResizeDirection.inward.rawValue) }
        public static var outward: FrameResizeDirection.Set { Set(rawValue: 1 << FrameResizeDirection.outward.rawValue) }
        public static var all: FrameResizeDirection.Set { Set(rawValue: inward.rawValue | outward.rawValue) }
        public init(_ direction: FrameResizeDirection) { self.init(rawValue: 1 << direction.rawValue) }
    }
}

@available(macOS 15.0, *)
extension FrameResizeDirection: Sendable {}
@available(macOS 15.0, *)
extension FrameResizeDirection: BitwiseCopyable {}
@available(macOS 15.0, *)
extension FrameResizeDirection.Set: Sendable {}
@available(macOS 15.0, *)
extension FrameResizeDirection.Set: BitwiseCopyable {}

// MARK: - Volumes e espaço (visionOS)

/// Como um volume se alinha ao mundo. No Mac não há efeito; o tipo existe para o nome resolver.
@available(macOS 15.0, *)
public struct WorldAlignmentBehavior: Equatable, Sendable {
    let valor: UInt8
    public static var automatic: WorldAlignmentBehavior { WorldAlignmentBehavior(valor: 0) }
    public static var adaptive: WorldAlignmentBehavior { WorldAlignmentBehavior(valor: 1) }
    public static var gravityAligned: WorldAlignmentBehavior { WorldAlignmentBehavior(valor: 2) }
    public static func == (a: WorldAlignmentBehavior, b: WorldAlignmentBehavior) -> Bool { a.valor == b.valor }
}

/// De quais pontos de vista um volume recebe atualização.
@available(macOS 15.0, *)
public struct VolumeViewpointUpdateStrategy: Sendable, Equatable {
    let valor: UInt8
    public static var all: VolumeViewpointUpdateStrategy { VolumeViewpointUpdateStrategy(valor: 0) }
    public static var supported: VolumeViewpointUpdateStrategy { VolumeViewpointUpdateStrategy(valor: 1) }
    public static func == (a: VolumeViewpointUpdateStrategy, b: VolumeViewpointUpdateStrategy) -> Bool { a.valor == b.valor }
}

// MARK: - Busca

/// Ação que fecha a busca ativa. O mOS ainda não guarda o estado de busca no ambiente, então chamar não faz nada.
@available(macOS 12.0, *)
public struct DismissSearchAction: Sendable {
    let acao: (@Sendable () -> Void)?
    public func callAsFunction() { acao?() }
}
