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
//    (_MOSGravacaoView, que mora aqui) desenham a gravação num ImageRenderer.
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
    /// mesmas views do Canvas, num ImageRenderer.
    public init(size: CGSize, label: Text? = nil, opaque: Bool = false, colorMode: ColorRenderingMode = .nonLinear,
                renderer: @escaping (inout GraphicsContext) -> Void) {
        let gravador = _MOSGraphicsRecorder(size: size)
        var contexto = GraphicsContext(_mosRecorder: gravador, environment: EnvironmentValues())
        renderer(&contexto)
        let desenho = ImageRenderer(content: _MOSGravacaoView(items: gravador.items, size: size))
        desenho.proposedSize = ProposedViewSize(size)
        desenho.isOpaque = opaque
        desenho.colorMode = colorMode
        self.init(nsImage: desenho.nsImage ?? NSImage(size: NSSize(width: size.width, height: size.height)))
    }
}

// MARK: - as views do que foi gravado (Canvas e Image(size:renderer:))

/// O que um GraphicsContext gravou, como views: uma camada por item, no quadro do contexto.
package struct _MOSGravacaoView: View {
    package var items: [_MOSGraphicsItem]
    package var size: CGSize

    package init(items: [_MOSGraphicsItem], size: CGSize) {
        self.items = items
        self.size = size
    }

    package var body: some View {
        ZStack(alignment: .topLeading) {
            Color.clear.frame(width: size.width, height: size.height)
            ForEach(0..<items.count, id: \.self) { i in
                mosCanvasItem(items[i], size: size)
            }
        }
        .frame(width: size.width, height: size.height, alignment: .topLeading)
        .clipped()
    }
}

/// Um caminho já pronto como forma (o retângulo da forma é o do Canvas).
private struct _MOSRecordedShape: Shape {
    var path: Path
    func path(in rect: CGRect) -> Path { path }
}

private func mosCanvasItem(_ item: _MOSGraphicsItem, size: CGSize) -> AnyView {
    var view: AnyView
    switch item.op {
    case let .path(path, shading, style):
        let shape = _MOSRecordedShape(path: path)
        let paint = mosShapeStyle(shading, size: size)
        switch style {
        case let .fill(fs): view = AnyView(shape.fill(paint, style: fs))
        case let .stroke(ss): view = AnyView(shape.stroke(paint, style: ss))
        }
        view = AnyView(view.frame(width: size.width, height: size.height))
    case let .text(text, shading, point, anchor):
        view = AnyView(mosShaded(text, shading, size: size)
            .fixedSize()
            .alignmentGuide(.leading) { d in d.width * anchor.x - point.x }
            .alignmentGuide(.top) { d in d.height * anchor.y - point.y })
    case let .textIn(text, shading, rect):
        view = AnyView(mosShaded(text, shading, size: size)
            .frame(width: rect.width, height: rect.height, alignment: .topLeading)
            .alignmentGuide(.leading) { _ in -rect.minX }
            .alignmentGuide(.top) { _ in -rect.minY })
    case let .image(image, rect):
        let sized: AnyView = rect.size == .zero
            ? AnyView(image.fixedSize())
            : AnyView(image.resizable().frame(width: rect.width, height: rect.height))
        view = AnyView(sized
            .alignmentGuide(.leading) { _ in -rect.minX }
            .alignmentGuide(.top) { _ in -rect.minY })
    }
    for clip in item.clips {
        view = AnyView(view.frame(width: size.width, height: size.height, alignment: .topLeading)
            .clipShape(_MOSRecordedShape(path: clip.path), style: clip.style))
    }
    if item.opacity != 1 { view = AnyView(view.opacity(item.opacity)) }
    return view
}

private func mosShaded(_ text: Text, _ shading: GraphicsContext.Shading?, size: CGSize) -> AnyView {
    guard let shading else { return AnyView(text) }
    return AnyView(text.foregroundStyle(mosShapeStyle(shading, size: size)))
}

/// O estilo de preenchimento de um Shading, com os pontos dos gradientes relativos ao Canvas.
private func mosShapeStyle(_ shading: GraphicsContext.Shading, size: CGSize) -> AnyShapeStyle {
    func unit(_ p: CGPoint) -> UnitPoint {
        UnitPoint(x: size.width > 0 ? p.x / size.width : 0, y: size.height > 0 ? p.y / size.height : 0)
    }
    switch shading.storage {
    case let .color(c): return AnyShapeStyle(c)
    case .foreground: return AnyShapeStyle(.foreground)
    case let .style(s): return s
    case let .levels(list): return list.first.map { mosShapeStyle($0, size: size) } ?? AnyShapeStyle(.foreground)
    case let .gradient(either, geometry, _):
        let g: Gradient
        switch either {
        case let .gradient(x): g = x
        case let .anyGradient(any): return AnyShapeStyle(any)
        }
        switch geometry {
        case let .axial(a, b):
            return AnyShapeStyle(LinearGradient(gradient: g, startPoint: unit(a), endPoint: unit(b)))
        case let .radial(c, r0, r1):
            return AnyShapeStyle(RadialGradient(gradient: g, center: unit(c), startRadius: r0, endRadius: r1))
        case let .radial2(c, r0, _, r1):
            return AnyShapeStyle(RadialGradient(gradient: g, center: unit(c), startRadius: r0, endRadius: r1))
        case let .conic(c, angle):
            return AnyShapeStyle(AngularGradient(gradient: g, center: unit(c), angle: angle))
        case let .angular(c, a0, a1):
            return AnyShapeStyle(AngularGradient(gradient: g, center: unit(c), startAngle: a0, endAngle: a1))
        case let .elliptical(r, _, _):
            return AnyShapeStyle(RadialGradient(gradient: g, center: unit(CGPoint(x: r.midX, y: r.midY)),
                                                startRadius: 0, endRadius: max(r.width, r.height) / 2))
        }
    default: return AnyShapeStyle(.foreground)
    }
}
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
