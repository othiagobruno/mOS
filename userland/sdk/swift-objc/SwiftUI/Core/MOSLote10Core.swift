// mOS — lote 10 do SwiftUI no módulo OpenSwiftUICore: tipos e membros do Core que os apps pedem e que têm de morar
// aqui para o nome mangled sair sem contexto de extensão. São eles:
//  - TextRenderer, _TextRendererViewModifier e View.textRenderer(_:). O mOS não produz Text.Layout (as linhas saem
//    do desenho de texto do AppKit do mOS, não de CTLine), então o modificador deixa o texto como está: o Text
//    continua a ser desenhado pelo caminho normal e o draw(layout:in:) do renderer não é chamado.
//  - GraphicsContext.draw(_: Text.Layout.Run/RunSlice, options:). Sem Text.Layout não há run para desenhar:
//    gravam nada, como um run vazio.
//  - GraphicsContext.withCGContext(content:): o CGContext de um NSImage focado do tamanho do contexto, com o eixo y
//    para baixo; o que o bloco desenha vira uma imagem gravada no contexto.
//  - Image(size:label:opaque:colorMode:renderer:): o renderer grava num GraphicsContext e as views do Canvas
//    (pelo gancho _mosVistaDaGravacao) desenham a gravação num ImageRenderer.
//  - EdgeInsets(_: NSDirectionalEdgeInsets).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import CoreGraphics
import MOSBridge

// MARK: - TextRenderer

/// Um valor que desenha o layout de um Text no lugar do desenho padrão.
@available(macOS 14.0, *)
public protocol TextRenderer: Animatable {
    func draw(layout: Text.Layout, in ctx: inout GraphicsContext)
    func sizeThatFits(proposal: ProposedViewSize, text: TextProxy) -> CGSize
    var displayPadding: EdgeInsets { get }
}

@available(macOS 14.0, *)
extension TextRenderer {
    public func sizeThatFits(proposal: ProposedViewSize, text: TextProxy) -> CGSize { text.sizeThatFits(proposal) }
    public var displayPadding: EdgeInsets { EdgeInsets() }
}

/// O modificador de View.textRenderer(_:). No mOS ele repassa a view: ver o cabeçalho.
@available(macOS 14.0, *)
@frozen
public struct _TextRendererViewModifier<Renderer>: ViewModifier, MultiViewModifier, PrimitiveViewModifier
    where Renderer: TextRenderer {
    @usableFromInline
    internal var renderer: Renderer

    @inlinable
    internal init(renderer: Renderer) {
        self.renderer = renderer
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<Self>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        body(_Graph(), inputs)
    }

    public typealias Body = Never
}

@available(macOS 14.0, *)
extension View {
    @inlinable
    nonisolated public func textRenderer<T>(_ renderer: T) -> some View where T: TextRenderer {
        modifier(_TextRendererViewModifier(renderer: renderer))
    }
}

// MARK: - desenho de Text.Layout

@available(macOS 14.0, *)
extension GraphicsContext {
    public func draw(_ run: Text.Layout.Run, options: Text.Layout.DrawingOptions = .init()) {}
    public func draw(_ slice: Text.Layout.RunSlice, options: Text.Layout.DrawingOptions = .init()) {}
}

// MARK: - withCGContext

@available(macOS 12.0, *)
extension GraphicsContext {
    /// Dá ao bloco o CGContext de um NSImage focado do tamanho do contexto, com o eixo y para baixo (o
    /// lockFocusFlipped do AppKit do mOS, o mesmo do ImageRenderer). O que ele desenha entra no contexto como uma
    /// imagem desse tamanho; como nas outras imagens do gravador, só a posição segue a transformação.
    public func withCGContext(content: (CGContext) throws -> Void) rethrows {
        let tamanho = storage.recorder.size
        let quadro = CGSize(width: max(1, tamanho.width.rounded(.up)), height: max(1, tamanho.height.rounded(.up)))
        let imagem = NSImage(size: NSSize(width: quadro.width, height: quadro.height))
        imagem.lockFocusFlipped(true)
        defer {
            imagem.unlockFocus()   // reproduz o lote no bitmap da imagem
            _mosRecord(.image(Image(nsImage: imagem), CGRect(origin: .zero, size: quadro)))
        }
        guard let gc = mos_send(mos_class("NSGraphicsContext"), "currentContext"),
              let cg = mos_send(gc, "CGContext") else { return }
        try content(Unmanaged<CGContext>.fromOpaque(cg).takeUnretainedValue())
    }
}

// MARK: - Image desenhada por um renderer

@available(macOS 13.0, *)
extension Image {
    /// Uma imagem do tamanho dado, desenhada pelo renderer num GraphicsContext. O que ele grava é desenhado pelas
    /// mesmas views do Canvas (o gancho _mosVistaDaGravacao), num ImageRenderer. A imagem sai na hora, não no
    /// primeiro desenho como na Apple.
    public init(size: CGSize, label: Text? = nil, opaque: Bool = false, colorMode: ColorRenderingMode = .nonLinear,
                renderer: @escaping (inout GraphicsContext) -> Void) {
        let gravador = _MOSGraphicsRecorder(size: size)
        var contexto = GraphicsContext(_mosRecorder: gravador, environment: EnvironmentValues())
        renderer(&contexto)
        let vista = _mosVistaDaGravacao?(gravador.items, size) ?? AnyView(Color.clear.frame(width: size.width, height: size.height))
        let desenho = ImageRenderer(content: vista)
        desenho.proposedSize = ProposedViewSize(size)
        desenho.isOpaque = opaque
        desenho.colorMode = colorMode
        self.init(nsImage: desenho.nsImage ?? NSImage(size: NSSize(width: size.width, height: size.height)))
    }
}

// MARK: - gancho das views da gravação

/// As views de uma gravação moram no módulo OpenSwiftUI (alignmentGuide é de lá): o Canvas e o App instalam aqui a
/// função delas (_mosVistaGravada em SwiftUI/UI/MOSCanvas.swift).
nonisolated(unsafe) package var _mosVistaDaGravacao: (([_MOSGraphicsItem], CGSize) -> AnyView)?

// MARK: - EdgeInsets

@available(macOS 10.15, *)
extension EdgeInsets {
    /// Margens a partir de um NSDirectionalEdgeInsets (leading e trailing seguem a direção do layout).
    public init(_ nsEdgeInsets: NSDirectionalEdgeInsets) {
        self.init(top: nsEdgeInsets.top, leading: nsEdgeInsets.leading, bottom: nsEdgeInsets.bottom,
                  trailing: nsEdgeInsets.trailing)
    }
}
#endif
