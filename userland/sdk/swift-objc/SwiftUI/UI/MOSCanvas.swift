// mOS — Canvas com a assinatura da Apple. A cada corpo o renderer roda num GraphicsContext gravador
// (SwiftUI/Core/MOSGraphicsContext.swift), e o que ele gravou vira views: caminhos são formas preenchidas ou
// contornadas (cor, estilo do primeiro plano, ShapeStyle e gradientes linear/radial/cônico; a imagem
// em mosaico sai como o primeiro plano), textos e imagens ficam na
// posição pedida. Os símbolos (`symbols:`) não são desenhados: o resolveSymbol do mOS devolve nil. As views do que
// foi gravado saem de _MOSGravacaoView (SwiftUI/Core/MOSLote10Core.swift), a mesma do Image(size:renderer:).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import CoreGraphics
public import Foundation

@available(macOS 12.0, *)
public struct Canvas<Symbols> where Symbols: View {
    public var symbols: Symbols
    public var renderer: (inout GraphicsContext, CGSize) -> Void
    public var isOpaque: Bool
    public var colorMode: ColorRenderingMode
    public var rendersAsynchronously: Bool

    public init(opaque: Bool = false, colorMode: ColorRenderingMode = .nonLinear, rendersAsynchronously: Bool = false,
                renderer: @escaping (inout GraphicsContext, CGSize) -> Void, @ViewBuilder symbols: () -> Symbols) {
        self.symbols = symbols()
        self.renderer = renderer
        self.isOpaque = opaque
        self.colorMode = colorMode
        self.rendersAsynchronously = rendersAsynchronously
    }
}

@available(macOS 12.0, *)
extension Canvas where Symbols == EmptyView {
    public init(opaque: Bool = false, colorMode: ColorRenderingMode = .nonLinear, rendersAsynchronously: Bool = false,
                renderer: @escaping (inout GraphicsContext, CGSize) -> Void) {
        self.init(opaque: opaque, colorMode: colorMode, rendersAsynchronously: rendersAsynchronously,
                  renderer: renderer, symbols: { EmptyView() })
    }
}

@available(macOS 12.0, *)
extension Canvas: View {
    public var body: some View {
        GeometryReader { proxy in
            _MOSCanvasBody(size: proxy.size, renderer: renderer)
        }
    }
}

private struct _MOSCanvasBody: View {
    var size: CGSize
    var renderer: (inout GraphicsContext, CGSize) -> Void
    @Environment(\.self) private var environment

    var body: some View {
        let recorder = _MOSGraphicsRecorder(size: size)
        var context = GraphicsContext(_mosRecorder: recorder, environment: environment)
        renderer(&context, size)
        return _MOSGravacaoView(items: recorder.items, size: size)
    }
}

#endif
