// mOS — lote 48 do SwiftUI (Core): nomes públicos do SwiftUICore do macOS que o mOS ainda não exportava, com as
// assinaturas do x86_64-apple-macos.swiftinterface do SwiftUICore.
//  - EdgeInsets.inset(by:edges:) soma a cada borda o maior dos dois cantos dela.
//  - ScrollPhase ganha o debugDescription do CustomDebugStringConvertible.
//  - GeometryProxy: o mOS não desenha cantos concêntricos de janela nem margens de conteúdo do sistema. Por isso
//    concentricCornerRadii fica nil e contentMargins(for:edges:) fica zero, como numa view fora de um contêiner que as
//    defina.
//  - Text.speechAdjustedPitch/speechAnnouncementsQueued, Color.headroom e Image.symbolColorRenderingMode devolvem o
//    valor como veio: o mOS não tem leitor de tela, saída HDR nem renderização de símbolos por camada.
//  - AccessibilityCustomContentKey.init(LocalizedStringResource) usa o Text do recurso.
//  - EnvironmentValues.buttonSizing fica em .automatic: o modificador buttonSizing(_:) do mOS ainda não grava nada.
public import Foundation
public import CoreGraphics
public import AppKit
import ObjectiveC
public import CoreText

@available(macOS 26.0, *)
extension EdgeInsets {
    public func inset(by corners: RectangleCornerInsets, edges: Edge.Set = .all) -> EdgeInsets {
        var r = self
        if edges.contains(.top) { r.top += max(corners.topLeading.height, corners.topTrailing.height) }
        if edges.contains(.bottom) { r.bottom += max(corners.bottomLeading.height, corners.bottomTrailing.height) }
        if edges.contains(.leading) { r.leading += max(corners.topLeading.width, corners.bottomLeading.width) }
        if edges.contains(.trailing) { r.trailing += max(corners.topTrailing.width, corners.bottomTrailing.width) }
        return r
    }
}

@available(macOS 14.0, *)
extension ScrollPhase: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .idle: return "idle"
        case .tracking: return "tracking"
        case .interacting: return "interacting"
        case .decelerating: return "decelerating"
        case .animating: return "animating"
        }
    }
}

@available(macOS 26.0, *)
extension GeometryProxy {
    public var concentricCornerRadii: RectangleCornerRadii? { nil }
    public func concentricCornerRadii(in frame: CGRect) -> RectangleCornerRadii? { nil }
    public func contentMargins(for guide: ContentMarginGuide, edges: Edge.Set = .all) -> EdgeInsets { EdgeInsets() }
}

@available(macOS 26.0, *)
extension Text {
    public func speechAdjustedPitch(_ value: Double) -> Text { self }
    public func speechAnnouncementsQueued(_ value: Bool = true) -> Text { self }
}

@available(macOS 26.0, *)
extension Color {
    public func headroom(_ headroom: Double?) -> Color { self }
}

@available(macOS 26.0, *)
extension Image {
    public func symbolColorRenderingMode(_ mode: SymbolColorRenderingMode?) -> Image { self }
}

@available(macOS 26.0, *)
extension AccessibilityCustomContentKey {
    @_disfavoredOverload public init(_ label: LocalizedStringResource) { self.init(Text(label)) }
}

@available(macOS 26.0, *)
extension EnvironmentValues {
    public var buttonSizing: ButtonSizing { .automatic }
}

// MARK: - TapGesture com inputKinds
// O mOS só tem mouse e trackpad, que entram em .all: o tipo de entrada não muda o gesto.
@available(macOS 26.0, *)
extension TapGesture {
    nonisolated public init(count: Int = 1, inputKinds: GestureInputKinds = .all) { self.init(count: count) }
}

// MARK: - lote 51 (Core)

extension VerticalAlignment {
    /// O centro da primeira linha de texto (o mesmo guia que o _firstTextLineCenter).
    public static var firstTextLineCenter: VerticalAlignment { _firstTextLineCenter }
}

/// O sistema visual novo do macOS 26 (vidro). O estado fica numa extensão no módulo SwiftUI, como no SDK.
public struct Solarium {}

// MARK: - lote 52 (Core): Text.Measurements

extension Text {
    /// Mede o tamanho de um Text para uma proposta, pelo layout do grafo (um host à parte, só com layout), como o
    /// sizeThatFits do texto na tela.
    public struct Measurements {
        public struct Context {
            var writingMode: Text.WritingMode?
            var textSuffix: Text.Suffix?
            @_spi(Private) public init(writingMode: Text.WritingMode? = nil, textSuffix: Text.Suffix? = nil) {
                self.writingMode = writingMode
                self.textSuffix = textSuffix
            }
        }

        public init() {}

        @_spi(Private) public func size(of text: Text, in size: CGSize, context: Context) -> CGSize {
            let w: CGFloat? = size.width.isFinite && size.width > 0 ? size.width : nil
            let h: CGFloat? = size.height.isFinite && size.height > 0 ? size.height : nil
            var r = CGSize.zero
            Update.dispatchImmediately(reason: nil) {
                var options = _RendererConfiguration.StdoutOptions()
                options.surface = CGSize(width: 1, height: 1)
                let host = StdoutRendererHost(rootView: text, environment: EnvironmentValues(), options: options)
                r = host.sizeThatFits(_ProposedSize(width: w, height: h))
            }
            return r
        }
    }
}

// MARK: - lote 54 (Core): tipos do UIKit (SwiftUI de iOSSupport)

extension ImageRenderer {
    /// A imagem renderizada como UIImage, quando o processo carrega o UIKit do mOS; sem ele, nil.
    final public var uiImage: UIImage? { _uiImage }
    final public var _uiImage: UIImage? {
        guard objc_lookUpClass("UIImage") != nil, let cg = cgImage else { return nil }
        return UIImage(cgImage: Unmanaged.passUnretained(cg).toOpaque(), scale: scale, orientation: 0)
    }
}

extension DynamicTypeSize {
    /// Os nomes das categorias de tamanho de texto do UIKit (os valores de UIContentSizeCategory).
    public init?(_ uiSizeCategory: UIContentSizeCategory) {
        switch uiSizeCategory.rawValue {
        case "UICTContentSizeCategoryXS": self = .xSmall
        case "UICTContentSizeCategoryS": self = .small
        case "UICTContentSizeCategoryM": self = .medium
        case "UICTContentSizeCategoryL": self = .large
        case "UICTContentSizeCategoryXL": self = .xLarge
        case "UICTContentSizeCategoryXXL": self = .xxLarge
        case "UICTContentSizeCategoryXXXL": self = .xxxLarge
        case "UICTContentSizeCategoryAccessibilityM": self = .accessibility1
        case "UICTContentSizeCategoryAccessibilityL": self = .accessibility2
        case "UICTContentSizeCategoryAccessibilityXL": self = .accessibility3
        case "UICTContentSizeCategoryAccessibilityXXL": self = .accessibility4
        case "UICTContentSizeCategoryAccessibilityXXXL": self = .accessibility5
        default: return nil
        }
    }
}

extension LayoutDirection {
    public init?(_ uiLayoutDirection: UITraitEnvironmentLayoutDirection) {
        switch uiLayoutDirection {
        case .leftToRight: self = .leftToRight
        case .rightToLeft: self = .rightToLeft
        default: return nil
        }
    }
}

extension LegibilityWeight {
    public init?(_ uiLegibilityWeight: UILegibilityWeight) {
        switch uiLegibilityWeight {
        case .regular: self = .regular
        case .bold: self = .bold
        default: return nil
        }
    }
}

extension UserInterfaceSizeClass {
    public init?(_ uiUserInterfaceSizeClass: UIUserInterfaceSizeClass) {
        switch uiUserInterfaceSizeClass {
        case .compact: self = .compact
        case .regular: self = .regular
        default: return nil
        }
    }
}

// MARK: - lote 55 (Core): View.lineHeight (macOS 26)

@available(macOS 26.0, *)
extension View {
    /// A altura das linhas do texto. O mOS a aplica como espaço entre as linhas, medido para o corpo de 13 pt do
    /// macOS; `.variable` e `.normal` deixam o espaçamento da fonte.
    nonisolated public func lineHeight(_ lineHeight: AttributedString.LineHeight?) -> some View {
        lineSpacing(lineHeight?._mosEspacoExtra(tamanhoDaFonte: 13) ?? 0)
    }
}

// MARK: - lote 55 (Core): StaticIf com um predicado só no ramo verdadeiro e View.staticIf (SPI da Apple)

extension StaticIf where Predicate: ViewInputPredicate, TrueBody: View, FalseBody: View {
    public init(_ predicate: Predicate, then: () -> TrueBody) where FalseBody == EmptyView {
        self.init(predicate, then: then, else: { EmptyView() })
    }
}

extension View {
    /// Escolhe entre duas transformações da view pelo predicado, avaliado sobre as entradas do grafo.
    nonisolated public func staticIf<Predicate, TrueBody, FalseBody>(
        _ predicate: Predicate, then: (Self) -> TrueBody, else: (Self) -> FalseBody
    ) -> some View where Predicate: ViewInputPredicate, TrueBody: View, FalseBody: View {
        StaticIf(predicate, then: { then(self) }, else: { `else`(self) })
    }

    /// Aplica a transformação quando o predicado vale; senão, deixa a view como está.
    nonisolated public func staticIf<Predicate, TrueBody>(
        _ predicate: Predicate, then: (Self) -> TrueBody
    ) -> some View where Predicate: ViewInputPredicate, TrueBody: View {
        StaticIf(predicate, then: { then(self) }, else: { self })
    }
}
