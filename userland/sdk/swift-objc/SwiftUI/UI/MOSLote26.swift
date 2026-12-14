// mOS: lote 26 do SwiftUI. As transições de navegação, a configuração da fonte de uma transição casada, os
// reconhecedores de gesto do AppKit dentro do SwiftUI, os traços da Touch Bar, o zoom de acessibilidade, a barra de
// conteúdo e os rotores montados com o construtor.
public import AppKit
public import Foundation
public import OpenSwiftUICore

// MARK: - transições de navegação

@available(macOS 15.0, *)
public struct _NavigationTransitionInputs: Sendable {}

@available(macOS 15.0, *)
public struct _NavigationTransitionOutputs: Sendable {}

/// Como a pilha de navegação troca de tela. O NavigationStack do mOS troca sem animação: as transições só existem
/// para o app compilar e escolher uma.
@available(macOS 15.0, *)
public protocol NavigationTransition {
    func _outputs(for inputs: _NavigationTransitionInputs) -> _NavigationTransitionOutputs
}

@available(macOS 15.0, *)
public struct AutomaticNavigationTransition: NavigationTransition {
    public func _outputs(for inputs: _NavigationTransitionInputs) -> _NavigationTransitionOutputs { .init() }
}

@available(macOS 15.0, *)
extension NavigationTransition where Self == AutomaticNavigationTransition {
    public static var automatic: AutomaticNavigationTransition { AutomaticNavigationTransition() }
}

@available(macOS 15.0, *)
public struct AnyNavigationTransition: NavigationTransition {
    internal let base: any NavigationTransition
    public init(_ transition: some NavigationTransition) { base = transition }
    public func _outputs(for inputs: _NavigationTransitionInputs) -> _NavigationTransitionOutputs {
        base._outputs(for: inputs)
    }
}

@available(macOS 15.0, *)
extension View {
    nonisolated public func navigationTransition(_ style: some NavigationTransition) -> some View { self }
}

// MARK: - fonte de uma transição casada

/// O que a origem de uma transição casada mostra durante a animação (sombra, recorte, fundo).
@available(macOS 15.0, *)
public struct _ResolvedMatchedTransitionSourceConfiguration: Sendable {
    internal var sombra: (cor: Color, raio: CGFloat, x: CGFloat, y: CGFloat)?
    internal var recorte: RoundedRectangle?
    internal var fundo: Color?
}

@available(macOS 15.0, *)
public protocol MatchedTransitionSourceConfiguration: Sendable {
    func _update(configuration: inout _ResolvedMatchedTransitionSourceConfiguration)
}

@available(macOS 15.0, *)
public struct EmptyMatchedTransitionSourceConfiguration: MatchedTransitionSourceConfiguration {
    public func _update(configuration: inout _ResolvedMatchedTransitionSourceConfiguration) {}
}

private struct _MOSFonteComSombra<Base: MatchedTransitionSourceConfiguration>: MatchedTransitionSourceConfiguration {
    let base: Base
    let cor: Color, raio: CGFloat, x: CGFloat, y: CGFloat
    func _update(configuration: inout _ResolvedMatchedTransitionSourceConfiguration) {
        base._update(configuration: &configuration)
        configuration.sombra = (cor, raio, x, y)
    }
}

private struct _MOSFonteRecortada<Base: MatchedTransitionSourceConfiguration>: MatchedTransitionSourceConfiguration {
    let base: Base
    let forma: RoundedRectangle
    func _update(configuration: inout _ResolvedMatchedTransitionSourceConfiguration) {
        base._update(configuration: &configuration)
        configuration.recorte = forma
    }
}

private struct _MOSFonteComFundo<Base: MatchedTransitionSourceConfiguration>: MatchedTransitionSourceConfiguration {
    let base: Base
    let cor: Color
    func _update(configuration: inout _ResolvedMatchedTransitionSourceConfiguration) {
        base._update(configuration: &configuration)
        configuration.fundo = cor
    }
}

@available(macOS 15.0, *)
extension MatchedTransitionSourceConfiguration {
    public func shadow(color: Color = Color(.sRGBLinear, white: 0, opacity: 0.33), radius: CGFloat, x: CGFloat = 0,
                       y: CGFloat = 0) -> some MatchedTransitionSourceConfiguration {
        _MOSFonteComSombra(base: self, cor: color, raio: radius, x: x, y: y)
    }
    public func clipShape(_ shape: RoundedRectangle) -> some MatchedTransitionSourceConfiguration {
        _MOSFonteRecortada(base: self, forma: shape)
    }
    public func background(_ style: Color) -> some MatchedTransitionSourceConfiguration {
        _MOSFonteComFundo(base: self, cor: style)
    }
}

@available(macOS 15.0, *)
extension View {
    /// Marca a view como origem de uma transição casada. O mOS não anima a troca de tela: a marca não muda o desenho.
    nonisolated public func matchedTransitionSource(id: some Hashable, in namespace: Namespace.ID,
        configuration: (EmptyMatchedTransitionSourceConfiguration) -> some MatchedTransitionSourceConfiguration) -> some View {
        self
    }
}

// MARK: - reconhecedores de gesto do AppKit

/// Converte os pontos de um reconhecedor do AppKit para os espaços de coordenadas do SwiftUI. O mOS ainda não
/// entrega eventos do AppKit a reconhecedores dentro do SwiftUI: as posições saem na origem.
@available(macOS 26.0, *)
public struct NSGestureRecognizerRepresentableCoordinateSpaceConverter {
    public func convert(globalPoint: CGPoint, to coordinateSpace: some CoordinateSpaceProtocol = .local) -> CGPoint {
        globalPoint
    }
    public var localLocation: CGPoint { location(in: .local) }
    public func location(in coordinateSpace: some CoordinateSpaceProtocol) -> CGPoint { .zero }
    public var localVelocity: CGPoint? { velocity(in: .local) }
    public func velocity(in coordinateSpace: some CoordinateSpaceProtocol) -> CGPoint? { nil }
    public var localTranslation: CGPoint? { translation(in: .local) }
    public func translation(in coordinateSpace: some CoordinateSpaceProtocol) -> CGPoint? { nil }
}

@available(macOS 26.0, *)
@preconcurrency @MainActor
public protocol NSGestureRecognizerRepresentable {
    associatedtype NSGestureRecognizerType: NSGestureRecognizer
    associatedtype Coordinator = Void
    typealias Context = NSGestureRecognizerRepresentableContext<Self>
    typealias CoordinateSpaceConverter = NSGestureRecognizerRepresentableCoordinateSpaceConverter
    func makeCoordinator(converter: Self.CoordinateSpaceConverter) -> Self.Coordinator
    func makeNSGestureRecognizer(context: Self.Context) -> Self.NSGestureRecognizerType
    func updateNSGestureRecognizer(_ recognizer: Self.NSGestureRecognizerType, context: Self.Context)
    func handleNSGestureRecognizerAction(_ recognizer: Self.NSGestureRecognizerType, context: Self.Context)
}

@available(macOS 26.0, *)
extension NSGestureRecognizerRepresentable {
    public func updateNSGestureRecognizer(_ recognizer: Self.NSGestureRecognizerType, context: Self.Context) {}
    public func handleNSGestureRecognizerAction(_ recognizer: Self.NSGestureRecognizerType, context: Self.Context) {}
}

@available(macOS 26.0, *)
extension NSGestureRecognizerRepresentable where Self.Coordinator == () {
    public func makeCoordinator(converter: Self.CoordinateSpaceConverter) {}
}

@available(macOS 26.0, *)
public struct NSGestureRecognizerRepresentableContext<Representable> where Representable: NSGestureRecognizerRepresentable {
    public let coordinator: Representable.Coordinator
    public let converter: NSGestureRecognizerRepresentableCoordinateSpaceConverter
}

/// Cria o reconhecedor e o coordenador uma vez, quando a view aparece. O reconhecedor fica guardado, mas os eventos
/// do mOS ainda não chegam a ele.
private struct _MOSReconhecedor<R: NSGestureRecognizerRepresentable>: ViewModifier {
    let representavel: R
    @State private var feito: (NSGestureRecognizer, Any)?

    func body(content: Content) -> some View {
        content.onAppear {
            guard feito == nil else { return }
            let conv = NSGestureRecognizerRepresentableCoordinateSpaceConverter()
            let coord = representavel.makeCoordinator(converter: conv)
            let ctx = NSGestureRecognizerRepresentableContext<R>(coordinator: coord, converter: conv)
            let rec = representavel.makeNSGestureRecognizer(context: ctx)
            representavel.updateNSGestureRecognizer(rec, context: ctx)
            feito = (rec, coord)
        }
    }
}

@available(macOS 26.0, *)
extension View {
    nonisolated public func gesture(_ representable: some NSGestureRecognizerRepresentable) -> some View {
        modifier(_MOSReconhecedor(representavel: representable))
    }
}

// MARK: - traços da Touch Bar

@available(macOS 10.15, *)
@usableFromInline
internal struct TouchBarItemPresenceTraitKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: TouchBarItemPresence? { nil }
    @usableFromInline internal typealias Value = TouchBarItemPresence?
}

@available(macOS 10.15, *)
@usableFromInline
internal struct TouchBarItemPrincipalTraitKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: Bool { false }
    @usableFromInline internal typealias Value = Bool
}

@available(macOS 10.15, *)
@usableFromInline
internal struct TouchBarCustomizationLabelTraitKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: Text { Text("") }
    @usableFromInline internal typealias Value = Text
}

@available(macOS 10.15, *)
extension View {
    @inlinable nonisolated public func touchBarItemPresence(_ presence: TouchBarItemPresence) -> some View {
        return _trait(TouchBarItemPresenceTraitKey.self, presence)
    }
}

/// O modificador que pendura o conteúdo da Touch Bar numa view. O mOS não tem Touch Bar: a view sai como está.
@available(macOS 10.15, *)
public struct _TouchBarModifier<Content>: ViewModifier where Content: View {
    internal let conteudo: Content
    public func body(content: _ViewModifier_Content<_TouchBarModifier<Content>>) -> some View { content }
}

// MARK: - zoom de acessibilidade

@available(macOS 14.0, *)
extension View {
    /// O mOS não tem o gesto de zoom do leitor de tela: a ação nunca é chamada.
    nonisolated public func accessibilityZoomAction(_ handler: @escaping (AccessibilityZoomGestureAction) -> Void)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        ModifiedContent(content: self, modifier: AccessibilityAttachmentModifier(AccessibilityProperties()))
    }
}

// MARK: - barra do conteúdo

@available(macOS 15.4, *)
extension View {
    /// As barras de conteúdo (a de cima de um editor, a de baixo de uma lista) entram como uma faixa embaixo da view.
    nonisolated public func contentToolbar<Content>(for placement: ContentToolbarPlacement,
                                                    @ViewBuilder content: () -> Content) -> some View where Content: View {
        let barra = content()
        return VStack(spacing: 0) {
            self
            HStack { barra }.padding(.horizontal, 8).padding(.vertical, 4)
        }
    }

    nonisolated public func contentToolbar<Content>(for placement: ContentToolbarPlacement,
                                                    @ToolbarContentBuilder content: () -> Content) -> some View
    where Content: ToolbarContent {
        let itens = content()._mosToolbarItems
        return VStack(spacing: 0) {
            self
            HStack { ForEach(0..<itens.count, id: \.self) { i in itens[i].view } }
                .padding(.horizontal, 8).padding(.vertical, 4)
        }
    }
}

// MARK: - rotores montados com o construtor

@available(macOS 12.0, *)
extension View {
    /// O mOS não tem rotor de leitor de tela: as entradas não são lidas.
    nonisolated public func accessibilityRotor<Content>(_ label: Text,
        @AccessibilityRotorContentBuilder entries: @escaping () -> Content) -> some View where Content: AccessibilityRotorContent {
        self
    }
    nonisolated public func accessibilityRotor<Content>(_ systemRotor: AccessibilitySystemRotor,
        @AccessibilityRotorContentBuilder entries: @escaping () -> Content) -> some View where Content: AccessibilityRotorContent {
        self
    }
    nonisolated public func accessibilityRotor<Content>(_ labelKey: LocalizedStringKey,
        @AccessibilityRotorContentBuilder entries: @escaping () -> Content) -> some View where Content: AccessibilityRotorContent {
        self
    }
    @_disfavoredOverload
    nonisolated public func accessibilityRotor<L, Content>(_ label: L,
        @AccessibilityRotorContentBuilder entries: @escaping () -> Content) -> some View
    where L: StringProtocol, Content: AccessibilityRotorContent {
        self
    }
}
