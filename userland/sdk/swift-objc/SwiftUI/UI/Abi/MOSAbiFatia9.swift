// mOS — fatia 9 da ABI do SwiftUI: tipos e membros públicos do swiftinterface do SDK que o módulo de UI não tinha.
// Os nomes e as assinaturas seguem o swiftinterface; os corpos são do mOS.
public import Foundation
@_spi(ForOpenSwiftUIOnly)
public import OpenSwiftUICore

// MARK: - papéis de botão

@available(macOS 26.0, *)
extension ButtonRole {
    // ButtonRole guarda um UInt8 privado (destructive = 1, cancel = 4); os papéis novos usam os bits seguintes.
    // No swiftinterface são `static let`; como propriedade calculada o getter e o descritor têm o mesmo nome.
    /// Botão que confirma a operação do diálogo.
    public static var confirm: ButtonRole { unsafeBitCast(UInt8(1 << 3), to: ButtonRole.self) }
    /// Botão que fecha a janela ou o painel.
    public static var close: ButtonRole { unsafeBitCast(UInt8(1 << 4), to: ButtonRole.self) }
}

// MARK: - rótulos e modos simples

/// O rótulo da tecla Return do teclado virtual. O mOS só tem teclado físico: o valor é guardado e não muda a tecla.
@available(macOS 12.0, *)
public struct SubmitLabel: Sendable {
    let raw: Int
    public static var done: SubmitLabel { SubmitLabel(raw: 0) }
    public static var go: SubmitLabel { SubmitLabel(raw: 1) }
    public static var send: SubmitLabel { SubmitLabel(raw: 2) }
    public static var join: SubmitLabel { SubmitLabel(raw: 3) }
    public static var route: SubmitLabel { SubmitLabel(raw: 4) }
    public static var search: SubmitLabel { SubmitLabel(raw: 5) }
    public static var `return`: SubmitLabel { SubmitLabel(raw: 6) }
    public static var next: SubmitLabel { SubmitLabel(raw: 7) }
    public static var `continue`: SubmitLabel { SubmitLabel(raw: 8) }
}

/// Como a rolagem dispensa o teclado virtual (no mOS não há teclado virtual a dispensar).
@available(macOS 13.0, *)
public struct ScrollDismissesKeyboardMode: Sendable {
    let raw: Int
    public static var automatic: ScrollDismissesKeyboardMode { ScrollDismissesKeyboardMode(raw: 0) }
    public static var immediately: ScrollDismissesKeyboardMode { ScrollDismissesKeyboardMode(raw: 1) }
    public static var interactively: ScrollDismissesKeyboardMode { ScrollDismissesKeyboardMode(raw: 2) }
    public static var never: ScrollDismissesKeyboardMode { ScrollDismissesKeyboardMode(raw: 3) }
}

/// Se um espaçador cresce com o espaço livre (flexible) ou fica com o tamanho mínimo (fixed).
@available(macOS 26.0, *)
public struct SpacerSizing: Sendable {
    let flexivel: Bool
    public static let flexible = SpacerSizing(flexivel: true)
    public static let fixed = SpacerSizing(flexivel: false)
}

/// Quando a barra de ferramentas aparece com a janela em tela cheia.
@available(macOS 15.0, *)
public struct WindowToolbarFullScreenVisibility: Sendable {
    let raw: Int
    public static let automatic = WindowToolbarFullScreenVisibility(raw: 0)
    public static let visible = WindowToolbarFullScreenVisibility(raw: 1)
    public static let onHover = WindowToolbarFullScreenVisibility(raw: 2)
}

/// Se o usuário pode personalizar um item da barra de ferramentas.
@available(macOS 14.0, *)
public struct ToolbarCustomizationBehavior: Sendable {
    let raw: Int
    public static var `default`: ToolbarCustomizationBehavior { ToolbarCustomizationBehavior(raw: 0) }
    public static var reorderable: ToolbarCustomizationBehavior { ToolbarCustomizationBehavior(raw: 1) }
    public static var disabled: ToolbarCustomizationBehavior { ToolbarCustomizationBehavior(raw: 2) }
}

/// Se a busca apresentada esconde o resto da barra de ferramentas.
@available(macOS 14.4, *)
public struct SearchPresentationToolbarBehavior {
    let raw: Int
    public static var automatic: SearchPresentationToolbarBehavior { SearchPresentationToolbarBehavior(raw: 0) }
    public static var avoidHidingContent: SearchPresentationToolbarBehavior { SearchPresentationToolbarBehavior(raw: 1) }
}

/// Identifica um aparelho remoto (cenas imersivas em outro aparelho). O mOS não tem aparelhos remotos: o valor só se
/// compara com outro.
@available(macOS 26.0, *)
public struct RemoteDeviceIdentifier: Sendable, Hashable {
    let id: String

    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    public static func == (lhs: RemoteDeviceIdentifier, rhs: RemoteDeviceIdentifier) -> Bool { lhs.id == rhs.id }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

/// Um evento da coroa digital. O Mac não tem coroa digital; o tipo existe para a assinatura dos modificadores.
public struct DigitalCrownEvent: Sendable {
    public var offset: Double
    public var velocity: Double
}

// MARK: - RotateGesture

/// O gesto de girar com dois dedos. O mOS não recebe eventos de rotação do trackpad: o gesto existe e não dispara
/// (como o MagnificationGesture).
@available(macOS 14.0, *)
public struct RotateGesture: Gesture, PrimitiveGesture {
    public struct Value: Equatable, Sendable {
        public var time: Date
        public var rotation: Angle
        public var velocity: Angle
        public var startAnchor: UnitPoint
        public var startLocation: CGPoint

        public static func == (a: Value, b: Value) -> Bool {
            a.time == b.time && a.rotation == b.rotation && a.velocity == b.velocity
                && a.startAnchor == b.startAnchor
                && a.startLocation.x == b.startLocation.x && a.startLocation.y == b.startLocation.y
        }
    }

    public var minimumAngleDelta: Angle

    nonisolated public init(minimumAngleDelta: Angle = .degrees(1)) {
        self.minimumAngleDelta = minimumAngleDelta
    }

    /// Um arrasto que nunca começa, com o valor da rotação: o grafo do gesto existe, mas nunca termina nem muda.
    var _mosInterno: _MapGesture<DragGesture, Value> {
        DragGesture(minimumDistance: .greatestFiniteMagnitude).map { v in
            Value(time: v.time, rotation: .zero, velocity: .zero, startAnchor: .center, startLocation: v.startLocation)
        }
    }

    nonisolated public static func _makeGesture(gesture: _GraphValue<RotateGesture>, inputs: _GestureInputs) -> _GestureOutputs<Value> {
        _MapGesture<DragGesture, Value>._makeGesture(gesture: gesture[\._mosInterno], inputs: inputs)
    }

    public typealias Body = Never
}

// MARK: - modificadores de CustomizableToolbarContent

/// Conteúdo de barra de ferramentas com um ajuste do mOS: só `hidden` muda os itens; o resto é guardado sem efeito,
/// porque a barra do mOS não tem personalização, vidro compartilhado nem margens por item.
@available(macOS 11.0, *)
public struct _MOSToolbarAjustado<Content>: CustomizableToolbarContent where Content: CustomizableToolbarContent {
    var conteudo: Content
    var escondido: Bool
    public var body: Never { return fatalError() }
    public var _mosToolbarItems: [_MOSToolbarItem] { escondido ? [] : conteudo._mosToolbarItems }
}

@available(macOS 11.0, *)
extension CustomizableToolbarContent {
    func _mosAjustado(escondido: Bool = false) -> _MOSToolbarAjustado<Self> {
        _MOSToolbarAjustado(conteudo: self, escondido: escondido)
    }

    nonisolated public func hidden(_ hidden: Bool = true) -> some CustomizableToolbarContent {
        _mosAjustado(escondido: hidden)
    }

    nonisolated public func contentMarginsRemoved(_ removed: Bool = true) -> some CustomizableToolbarContent {
        _mosAjustado()
    }

    nonisolated public func sharedBackgroundVisibility(_ visibility: Visibility) -> some CustomizableToolbarContent {
        _mosAjustado()
    }

    nonisolated public func customizationBehavior(_ behavior: ToolbarCustomizationBehavior) -> some CustomizableToolbarContent {
        _mosAjustado()
    }

    public func defaultCustomization() -> some CustomizableToolbarContent {
        _mosAjustado()
    }

    nonisolated public func matchedTransitionSource(id: some Hashable, in namespace: Namespace.ID) -> some CustomizableToolbarContent {
        _mosAjustado()
    }
}

@available(macOS 11.0, *)
extension Optional: CustomizableToolbarContent where Wrapped: CustomizableToolbarContent {}

@available(macOS 11.0, *)
extension _ConditionalContent: CustomizableToolbarContent
    where TrueContent: CustomizableToolbarContent, FalseContent: CustomizableToolbarContent {}
