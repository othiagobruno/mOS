// mOS — a API pública de desenho do GraphicsContext (a do Canvas), com as assinaturas da Apple. O upstream OpenSwiftUI
// não tem renderizador de GraphicsContext; no mOS o contexto é um gravador: cada fill/stroke/draw vira um item
// (_MOSGraphicsItem) com a transformação, a opacidade e os recortes do momento, e o Canvas do mOS
// (SwiftUI/UI/MOSCanvas.swift) desenha os itens com as views de forma, texto e imagem. Mora no módulo core porque o
// GraphicsContext é dele (no outro módulo o nome mangled ganharia contexto de extensão).
//
// O que fica de fora (stubs honestos): filtros (addFilter não aplica nada), símbolos do Canvas (resolveSymbol devolve
// nil, como quando não há símbolo com o id), clipToLayer (a máscara não recorta), recorte inverso, modos de mistura, e
// rotação/escala de texto e imagem (só a posição segue a transformação).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import Foundation
public import CoreGraphics

// MARK: - gravador

package enum _MOSGraphicsOp {
    /// caminho já na coordenada do Canvas
    case path(Path, GraphicsContext.Shading, PathDrawingStyle)
    /// texto com o ponto (já transformado) e a âncora
    case text(Text, GraphicsContext.Shading?, CGPoint, UnitPoint)
    /// texto num retângulo (origem transformada)
    case textIn(Text, GraphicsContext.Shading?, CGRect)
    /// imagem num retângulo (já transformado)
    case image(Image, CGRect)
}

package struct _MOSGraphicsClip {
    package var path: Path
    package var style: FillStyle
}

package struct _MOSGraphicsItem {
    package var op: _MOSGraphicsOp
    package var opacity: Double
    package var clips: [_MOSGraphicsClip]
}

package final class _MOSGraphicsRecorder {
    package var items: [_MOSGraphicsItem] = []
    package var size: CGSize
    package init(size: CGSize) { self.size = size }
}

extension GraphicsContext {
    /// Grava a operação com o estado atual. Caminhos e pontos saem na coordenada do Canvas.
    package func _mosRecord(_ op: _MOSGraphicsOp) {
        let t = storage.transform
        let placed: _MOSGraphicsOp
        switch op {
        case let .path(p, s, st): placed = .path(t.isIdentity ? p : p.applying(t), s, st)
        case let .text(x, s, pt, a): placed = .text(x, s, pt.applying(t), a)
        case let .textIn(x, s, r): placed = .textIn(x, s, r.applying(t))
        case let .image(i, r): placed = .image(i, r.applying(t))
        }
        storage.recorder.items.append(_MOSGraphicsItem(op: placed, opacity: storage.opacity, clips: storage.clips))
    }
}

// MARK: - estado e transformações

@available(macOS 12.0, *)
extension GraphicsContext {
    /// O ambiente da view que desenha.
    public var environment: EnvironmentValues { storage.environment }

    /// A transformação atual (do espaço do usuário para o do Canvas).
    public var transform: CGAffineTransform {
        get { storage.transform }
        set { _mosUnique(); storage.transform = newValue }
    }

    public mutating func scaleBy(x: CGFloat, y: CGFloat) {
        _mosUnique()
        storage.transform = CGAffineTransform(scaleX: x, y: y).concatenating(storage.transform)
    }

    public mutating func rotate(by angle: Angle) {
        _mosUnique()
        storage.transform = CGAffineTransform(rotationAngle: CGFloat(angle.radians)).concatenating(storage.transform)
    }

    public mutating func concatenate(_ matrix: CGAffineTransform) {
        _mosUnique()
        storage.transform = matrix.concatenating(storage.transform)
    }

    /// Recorta os desenhos seguintes ao caminho. A opção `.inverse` não é aplicada no mOS.
    public mutating func clip(to path: Path, style: FillStyle = FillStyle(), options: ClipOptions = ClipOptions()) {
        guard !options.contains(.inverse) else { return }
        _mosUnique()
        let t = storage.transform
        storage.clips.append(_MOSGraphicsClip(path: t.isIdentity ? path : path.applying(t), style: style))
    }

    /// A máscara de camada não recorta no mOS: o conteúdo da máscara é descartado.
    public mutating func clipToLayer(opacity: Double = 1, options: ClipOptions = ClipOptions(),
                                     content: (inout GraphicsContext) throws -> Void) rethrows {
        var mask = GraphicsContext(_mosRecorder: _MOSGraphicsRecorder(size: storage.recorder.size),
                                   environment: storage.environment)
        try content(&mask)
    }

    /// O retângulo que contém o recorte atual, no espaço do usuário.
    public var clipBoundingRect: CGRect {
        var rect = CGRect(origin: .zero, size: storage.recorder.size)
        for c in storage.clips { rect = rect.intersection(c.path.boundingRect) }
        return rect.applying(storage.transform.inverted())
    }

    /// Desenha numa camada nova: no mOS a camada é uma cópia do contexto (mesmo gravador, estado próprio).
    public func drawLayer(content: (inout GraphicsContext) throws -> Void) rethrows {
        var copy = self
        copy._mosUnique()
        try content(&copy)
    }
}

// MARK: - formas

@available(macOS 12.0, *)
extension GraphicsContext {
    public func fill(_ path: Path, with shading: Shading, style: FillStyle = FillStyle()) {
        _mosRecord(.path(path, shading, .fill(style)))
    }

    public func stroke(_ path: Path, with shading: Shading, style: StrokeStyle) {
        _mosRecord(.path(path, shading, .stroke(style)))
    }

    public func stroke(_ path: Path, with shading: Shading, lineWidth: CGFloat = 1) {
        stroke(path, with: shading, style: StrokeStyle(lineWidth: lineWidth))
    }
}

@available(macOS 12.0, *)
extension GraphicsContext.Shading {
    public static func color(_ color: Color) -> GraphicsContext.Shading {
        .init(storage: .color(color))
    }

    public static func color(_ colorSpace: Color.RGBColorSpace = .sRGB, red: Double, green: Double, blue: Double,
                             opacity: Double = 1) -> GraphicsContext.Shading {
        .init(storage: .color(Color(colorSpace, red: red, green: green, blue: blue, opacity: opacity)))
    }

    public static func color(_ colorSpace: Color.RGBColorSpace = .sRGB, white: Double,
                             opacity: Double = 1) -> GraphicsContext.Shading {
        .init(storage: .color(Color(colorSpace, white: white, opacity: opacity)))
    }

    public static var foreground: GraphicsContext.Shading { .init(storage: .foreground) }

    public static func style<S>(_ style: S) -> GraphicsContext.Shading where S: ShapeStyle {
        .init(storage: .style(AnyShapeStyle(style)))
    }

    public static func palette(_ array: [GraphicsContext.Shading]) -> GraphicsContext.Shading {
        .init(storage: .levels(array))
    }
}

// MARK: - texto e imagem

@available(macOS 12.0, *)
extension GraphicsContext {
    /// Um texto pronto para desenhar.
    public struct ResolvedText {
        package var text: Text
        package var _shading: Shading?

        /// O preenchimento do texto (o mOS só usa uma cor: o primeiro nível de uma paleta).
        public var shading: Shading {
            get { _shading ?? .foreground }
            set { _shading = newValue }
        }
    }

    /// Uma imagem pronta para desenhar. O mOS não mede a imagem aqui: `size` é zero.
    public struct ResolvedImage {
        package var image: Image
        public var size: CGSize { .zero }
        public var baseline: CGFloat { 0 }
        public var shading: Shading?
    }

    /// Uma view-símbolo do Canvas. O mOS não resolve símbolos (resolveSymbol devolve nil).
    public struct ResolvedSymbol {
        package init() {}
        public var size: CGSize { .zero }
    }

    public func resolve(_ text: Text) -> ResolvedText { ResolvedText(text: text, _shading: nil) }

    public func resolve(_ image: Image) -> ResolvedImage { ResolvedImage(image: image, shading: nil) }

    public func resolveSymbol<ID>(id: ID) -> ResolvedSymbol? where ID: Hashable { nil }

    public func draw(_ text: ResolvedText, at point: CGPoint, anchor: UnitPoint = .center) {
        _mosRecord(.text(text.text, text._shading, point, anchor))
    }

    public func draw(_ text: ResolvedText, in rect: CGRect) {
        _mosRecord(.textIn(text.text, text._shading, rect))
    }

    public func draw(_ text: Text, at point: CGPoint, anchor: UnitPoint = .center) {
        _mosRecord(.text(text, nil, point, anchor))
    }

    public func draw(_ text: Text, in rect: CGRect) {
        _mosRecord(.textIn(text, nil, rect))
    }

    public func draw(_ image: ResolvedImage, in rect: CGRect, style: FillStyle = FillStyle()) {
        _mosRecord(.image(image.image, rect))
    }

    public func draw(_ image: ResolvedImage, at point: CGPoint, anchor: UnitPoint = .center) {
        _mosRecord(.image(image.image, CGRect(origin: point, size: .zero)))
    }

    public func draw(_ image: Image, in rect: CGRect, style: FillStyle = FillStyle()) {
        _mosRecord(.image(image, rect))
    }

    public func draw(_ image: Image, at point: CGPoint, anchor: UnitPoint = .center) {
        _mosRecord(.image(image, CGRect(origin: point, size: .zero)))
    }

    public func draw(_ symbol: ResolvedSymbol, at point: CGPoint, anchor: UnitPoint = .center) {}

    public func draw(_ symbol: ResolvedSymbol, in rect: CGRect) {}
}

// MARK: - filtros (sem efeito no mOS)

@available(macOS 12.0, *)
extension GraphicsContext {
    /// Um filtro de camada. O mOS guarda o filtro e não o aplica.
    public struct Filter {
        package var kind: String
        package init(kind: String) { self.kind = kind }

        public static func projectionTransform(_ matrix: ProjectionTransform) -> Filter { Filter(kind: "projectionTransform") }
        public static func shadow(color: Color = Color(.sRGBLinear, white: 0, opacity: 0.33), radius: CGFloat,
                                  x: CGFloat = 0, y: CGFloat = 0, blendMode: BlendMode = .normal,
                                  options: ShadowOptions = ShadowOptions()) -> Filter { Filter(kind: "shadow") }
        public static func colorMultiply(_ color: Color) -> Filter { Filter(kind: "colorMultiply") }
        public static func colorMatrix(_ matrix: ColorMatrix) -> Filter { Filter(kind: "colorMatrix") }
        public static func hueRotation(_ angle: Angle) -> Filter { Filter(kind: "hueRotation") }
        public static func saturation(_ amount: Double) -> Filter { Filter(kind: "saturation") }
        public static func brightness(_ amount: Double) -> Filter { Filter(kind: "brightness") }
        public static func contrast(_ amount: Double) -> Filter { Filter(kind: "contrast") }
        public static func colorInvert(_ amount: Double = 1) -> Filter { Filter(kind: "colorInvert") }
        public static func grayscale(_ amount: Double) -> Filter { Filter(kind: "grayscale") }
        public static var luminanceToAlpha: Filter { Filter(kind: "luminanceToAlpha") }
        public static func blur(radius: CGFloat, options: BlurOptions = BlurOptions()) -> Filter { Filter(kind: "blur") }
        public static func alphaThreshold(min: Double, max: Double = 1, color: Color = Color.black) -> Filter {
            Filter(kind: "alphaThreshold")
        }
    }

    @frozen
    public struct ShadowOptions: OptionSet {
        public let rawValue: UInt32
        @inlinable public init(rawValue: UInt32) { self.rawValue = rawValue }
        @inlinable public static var shadowAbove: ShadowOptions { Self(rawValue: 1 << 0) }
        @inlinable public static var shadowOnly: ShadowOptions { Self(rawValue: 1 << 1) }
        @inlinable public static var invertsAlpha: ShadowOptions { Self(rawValue: 1 << 2) }
        @inlinable public static var disablesGroup: ShadowOptions { Self(rawValue: 1 << 3) }
    }

    @frozen
    public struct BlurOptions: OptionSet {
        public let rawValue: UInt32
        @inlinable public init(rawValue: UInt32) { self.rawValue = rawValue }
        @inlinable public static var opaque: BlurOptions { Self(rawValue: 1 << 0) }
        @inlinable public static var dithersResult: BlurOptions { Self(rawValue: 1 << 1) }
    }

    @frozen
    public struct FilterOptions: OptionSet {
        public let rawValue: UInt32
        @inlinable public init(rawValue: UInt32) { self.rawValue = rawValue }
        @inlinable public static var linearColor: FilterOptions { Self(rawValue: 1 << 0) }
    }

    /// Sem efeito no mOS: os desenhos seguintes saem sem o filtro.
    public mutating func addFilter(_ filter: Filter, options: FilterOptions = FilterOptions()) {}
}
#endif
