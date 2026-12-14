// mOS — Canvas com a assinatura da Apple. A cada corpo o renderer roda num GraphicsContext gravador
// (SwiftUI/Core/MOSGraphicsContext.swift), e o que ele gravou vira views: caminhos são formas preenchidas ou
// contornadas (cor, estilo do primeiro plano, ShapeStyle e gradientes linear/radial/cônico; a imagem
// em mosaico sai como o primeiro plano), textos e imagens ficam na
// posição pedida. Os símbolos (`symbols:`) não são desenhados: o resolveSymbol do mOS devolve nil. A mesma
// _mosVistaGravada desenha o Image(size:renderer:) do Core.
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
        _mosInstalarVistaDaGravacao()
        let recorder = _MOSGraphicsRecorder(size: size)
        var context = GraphicsContext(_mosRecorder: recorder, environment: environment)
        renderer(&context, size)
        return _mosVistaGravada(recorder.items, size: size)
    }
}

/// As views do que um GraphicsContext gravou: uma camada por item, no quadro do contexto. O Image(size:renderer:)
/// do Core (SwiftUI/Core/MOSLote10Core.swift) a usa pelo gancho _mosVistaDaGravacao, que o Canvas e o App instalam.
package func _mosVistaGravada(_ items: [_MOSGraphicsItem], size: CGSize) -> AnyView {
    AnyView(ZStack(alignment: .topLeading) {
        Color.clear.frame(width: size.width, height: size.height)
        ForEach(0..<items.count, id: \.self) { i in
            mosCanvasItem(items[i], size: size)
        }
    }
    .frame(width: size.width, height: size.height, alignment: .topLeading)
    .clipped())
}

/// Instala o gancho do Core uma vez.
package func _mosInstalarVistaDaGravacao() {
    if _mosVistaDaGravacao == nil { _mosVistaDaGravacao = _mosVistaGravada }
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
#endif
