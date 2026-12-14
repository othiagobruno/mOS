// Sexto lote: fase de rolagem, fundo de contêiner, tamanho de apresentação, campos de texto com formato de valor
// opcional e os inits com LocalizedStringResource.
public import Foundation
public import OpenSwiftUICore
public import CoreGraphics

// MARK: - fase de rolagem

/// O contexto de uma troca de fase: a geometria da rolagem e a velocidade.
@available(macOS 15.0, *)
public struct ScrollPhaseChangeContext {
    let _geometria: ScrollGeometry
    let _velocidade: CGVector?
    public var geometry: ScrollGeometry { _geometria }
    public var velocity: CGVector? { _velocidade }
}

@available(macOS 15.0, *)
extension View {
    /// Avisa as trocas de fase da rolagem. A ScrollView do mOS não informa fases (rola direto pela roda), então a
    /// ação não é chamada: a fase fica sempre `.idle`.
    nonisolated public func onScrollPhaseChange(_ action: @escaping (_ oldPhase: ScrollPhase, _ newPhase: ScrollPhase) -> Void) -> some View {
        self
    }
    nonisolated public func onScrollPhaseChange(_ action: @escaping (_ oldPhase: ScrollPhase, _ newPhase: ScrollPhase,
                                                                      _ context: ScrollPhaseChangeContext) -> Void) -> some View {
        self
    }
}

// MARK: - fundo de contêiner

/// Onde fica um fundo de contêiner: abas, navegação, divisão de navegação ou a janela.
@available(macOS 14.0, *)
public struct ContainerBackgroundPlacement: Sendable, Hashable {
    let nome: String
    public static let tabView = ContainerBackgroundPlacement(nome: "tabView")
    public static let navigation = ContainerBackgroundPlacement(nome: "navigation")
    public static let navigationSplitView = ContainerBackgroundPlacement(nome: "navigationSplitView")
    public static let window = ContainerBackgroundPlacement(nome: "window")
}

@available(macOS 14.0, *)
extension View {
    /// O fundo do contêiner. No mOS vai atrás da própria view, até as bordas (sem área segura) na janela.
    nonisolated public func containerBackground<V>(for container: ContainerBackgroundPlacement, alignment: Alignment = .center,
                                                   @ViewBuilder content: () -> V) -> some View where V: View {
        background(alignment: alignment) { content().ignoresSafeArea() }
    }
    nonisolated public func containerBackground<S>(_ style: S, for container: ContainerBackgroundPlacement) -> some View where S: ShapeStyle {
        background { Rectangle().fill(style).ignoresSafeArea() }
    }
}

// MARK: - tamanho de apresentação

/// A raiz de uma apresentação: mede o conteúdo.
@available(macOS 15.0, *)
public struct PresentationSizingRoot {
    let medir: (ProposedViewSize) -> CGSize
    public func sizeThatFits(_ proposal: ProposedViewSize) -> CGSize { medir(proposal) }
}

/// O contexto da apresentação (vazio, como na Apple).
@available(macOS 15.0, *)
public struct PresentationSizingContext {}

/// Como uma folha ou janela apresentada decide o tamanho.
@available(macOS 15.0, *)
public protocol PresentationSizing {
    func proposedSize(for root: PresentationSizingRoot, context: PresentationSizingContext) -> ProposedViewSize
}

/// O tamanho que o conteúdo pede.
@available(macOS 15.0, *)
public struct FittedPresentationSizing: PresentationSizing, Sendable {
    public func proposedSize(for root: PresentationSizingRoot, context: PresentationSizingContext) -> ProposedViewSize {
        ProposedViewSize(root.sizeThatFits(.unspecified))
    }
}

/// O tamanho padrão da plataforma.
@available(macOS 15.0, *)
public struct AutomaticPresentationSizing: PresentationSizing, Sendable {
    public func proposedSize(for root: PresentationSizingRoot, context: PresentationSizingContext) -> ProposedViewSize { .unspecified }
}

/// Ajusta nos eixos pedidos o que outro tamanho propõe.
@available(macOS 15.0, *)
struct _MOSPresentationSizingAjuste<Base: PresentationSizing>: PresentationSizing {
    var base: Base
    var horizontal: Bool
    var vertical: Bool
    var fixa: Bool
    func proposedSize(for root: PresentationSizingRoot, context: PresentationSizingContext) -> ProposedViewSize {
        let p = base.proposedSize(for: root, context: context)
        let ideal = root.sizeThatFits(.unspecified)
        // fitted: o eixo pedido fica no tamanho ideal; sticky: o eixo não encolhe abaixo do ideal
        var w = p.width, h = p.height
        if horizontal { w = fixa ? ideal.width : max(w ?? ideal.width, ideal.width) }
        if vertical { h = fixa ? ideal.height : max(h ?? ideal.height, ideal.height) }
        return ProposedViewSize(width: w, height: h)
    }
}

@available(macOS 15.0, *)
extension PresentationSizing where Self == FittedPresentationSizing {
    public static var fitted: FittedPresentationSizing { .init() }
}

@available(macOS 15.0, *)
extension PresentationSizing where Self == AutomaticPresentationSizing {
    public static var automatic: AutomaticPresentationSizing { .init() }
}

@available(macOS 15.0, *)
extension PresentationSizing {
    public func fitted(horizontal: Bool, vertical: Bool) -> some PresentationSizing {
        _MOSPresentationSizingAjuste(base: self, horizontal: horizontal, vertical: vertical, fixa: true)
    }
    public func sticky(horizontal: Bool, vertical: Bool) -> some PresentationSizing {
        _MOSPresentationSizingAjuste(base: self, horizontal: horizontal, vertical: vertical, fixa: false)
    }
}

/// O conteúdo da apresentação no tamanho que o PresentationSizing propõe (a medida é a do tamanho ideal do conteúdo).
@available(macOS 15.0, *)
private struct _MOSPresentationSizingModifier<S: PresentationSizing>: ViewModifier {
    var sizing: S
    @State private var ideal: CGSize = .zero

    func body(content: Content) -> some View {
        let medido = ideal
        let p = sizing.proposedSize(for: PresentationSizingRoot(medir: { _ in medido }), context: PresentationSizingContext())
        return content
            .fixedSize(horizontal: p.width != nil, vertical: p.height != nil)
            .background(GeometryReader { g in Color.clear.onAppear { ideal = g.size } })
            .frame(width: p.width.flatMap { $0 > 0 ? $0 : nil }, height: p.height.flatMap { $0 > 0 ? $0 : nil })
    }
}

@available(macOS 15.0, *)
extension View {
    /// O tamanho da folha ou janela que apresenta esta view.
    nonisolated public func presentationSizing(_ sizing: some PresentationSizing) -> some View {
        modifier(_MOSPresentationSizingModifier(sizing: sizing))
    }
}

// MARK: - campos de texto com formato e valor opcional

@available(macOS 12.0, *)
extension TextField {
    /// Campo ligado a um valor opcional por um estilo de formato: texto vazio vira nil.
    nonisolated public init<F>(value: Binding<F.FormatInput?>, format: F, prompt: Text? = nil,
                               @ViewBuilder label: () -> Label) where F: ParseableFormatStyle, F.FormatOutput == String {
        let texto = Binding<String>(
            get: { value.wrappedValue.map { format.format($0) } ?? "" },
            set: { novo in
                if novo.isEmpty { value.wrappedValue = nil }
                else if let v = try? format.parseStrategy.parse(novo) { value.wrappedValue = v }
            })
        self.init(text: texto, prompt: prompt, label: label)
    }
}

@available(macOS 12.0, *)
extension TextField where Label == Text {
    nonisolated public init<F>(_ titleKey: LocalizedStringKey, value: Binding<F.FormatInput?>, format: F, prompt: Text? = nil)
        where F: ParseableFormatStyle, F.FormatOutput == String {
        self.init(value: value, format: format, prompt: prompt) { Text(titleKey) }
    }
    @_disfavoredOverload
    nonisolated public init<S, F>(_ title: S, value: Binding<F.FormatInput>, format: F, prompt: Text? = nil)
        where S: StringProtocol, F: ParseableFormatStyle, F.FormatOutput == String {
        self.init(value: value, format: format, prompt: prompt) { Text(title) }
    }
    @_disfavoredOverload
    nonisolated public init<S, F>(_ title: S, value: Binding<F.FormatInput?>, format: F, prompt: Text? = nil)
        where S: StringProtocol, F: ParseableFormatStyle, F.FormatOutput == String {
        self.init(value: value, format: format, prompt: prompt) { Text(title) }
    }
    @_disfavoredOverload
    nonisolated public init(_ titleResource: LocalizedStringResource, text: Binding<String>) {
        self.init(text: text, prompt: nil) { Text(verbatim: String(localized: titleResource)) }
    }
}

// MARK: - LabeledContent com LocalizedStringResource

@available(macOS 13.0, *)
extension LabeledContent where Label == Text, Content: View {
    @_disfavoredOverload
    public init(_ titleResource: LocalizedStringResource, @ViewBuilder content: () -> Content) {
        self.init(content: content) { Text(verbatim: String(localized: titleResource)) }
    }
}

@available(macOS 13.0, *)
extension LabeledContent where Label == Text, Content == Text {
    @_disfavoredOverload
    public init<S>(_ titleResource: LocalizedStringResource, value: S) where S: StringProtocol {
        self.init(content: { Text(value) }) { Text(verbatim: String(localized: titleResource)) }
    }
    @_disfavoredOverload
    public init<F>(_ titleResource: LocalizedStringResource, value: F.FormatInput, format: F)
        where F: FormatStyle, F.FormatInput: Equatable, F.FormatOutput == String {
        self.init(content: { Text(format.format(value)) }) { Text(verbatim: String(localized: titleResource)) }
    }
}
