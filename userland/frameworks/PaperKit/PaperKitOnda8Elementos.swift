// mOS — PaperKit (onda 8): o protocolo Markup e os elementos de uma anotação (ShapeMarkup, ImageMarkup, LinkMarkup,
// LoupeMarkup). As regras são as do PaperKit do macOS: o quadro (frame) é o retângulo do elemento antes da rotação, que
// gira em volta do centro dele; o renderFrame é o retângulo que o desenho ocupa (o quadro girado, com meia espessura
// do traço a mais nas formas); o featureSet diz quais recursos do formato o elemento usa.

import Foundation
import CoreGraphics
import AppKit

// MARK: - Markup

public protocol Markup: Sendable {
    var elementID: MarkupOrderedSet.ElementID { get }
    var renderFrame: CGRect { get }
    mutating func applyTransform(_ transform: CGAffineTransform)
    var featureSet: FeatureSet { get }
    mutating func removeContentUnsupported(by featureSet: FeatureSet) -> Bool
    var frame: CGRect { get set }
    var rotation: CGFloat { get set }
    var allowedInteractions: MarkupInteractions { get set }
}

extension Markup {
    /// Aplica uma transformação afim ao elemento: o centro do quadro vai para o ponto transformado, os lados mudam de
    /// tamanho pela escala de cada eixo e o ângulo da transformação soma na rotação.
    public mutating func applyTransform(_ transform: CGAffineTransform) {
        let f = frame
        let centro = CGPoint(x: f.midX, y: f.midY).applying(transform)
        let sx = (transform.a * transform.a + transform.b * transform.b).squareRoot()
        let sy = (transform.c * transform.c + transform.d * transform.d).squareRoot()
        let w = f.width * sx, h = f.height * sy
        frame = CGRect(x: centro.x - w / 2, y: centro.y - h / 2, width: w, height: h)
        let giro = CGFloat(atan2(Double(transform.b), Double(transform.a)))
        if giro != 0 { rotation += giro }
    }
}

// MARK: - Geometria comum

/// O retângulo que contém `quadro` girado de `rotacao` radianos em volta do próprio centro.
internal func pkQuadroGirado(_ quadro: CGRect, _ rotacao: CGFloat) -> CGRect {
    guard rotacao != 0, !quadro.isNull else { return quadro }
    let c = CGPoint(x: quadro.midX, y: quadro.midY)
    let t = CGAffineTransform(translationX: c.x, y: c.y).rotated(by: rotacao).translatedBy(x: -c.x, y: -c.y)
    return quadro.applying(t)
}

/// A transformação que leva o quadrado unitário ao quadro e depois gira em volta do centro dele.
internal func pkTransformacaoDoQuadro(_ quadro: CGRect, _ rotacao: CGFloat) -> CGAffineTransform {
    let c = CGPoint(x: quadro.midX, y: quadro.midY)
    var t = CGAffineTransform(translationX: c.x, y: c.y)
    if rotacao != 0 { t = t.rotated(by: rotacao) }
    t = t.translatedBy(x: -quadro.width / 2, y: -quadro.height / 2)
    return t.scaledBy(x: quadro.width, y: quadro.height)
}

internal func pkCorTransparente(_ cor: CGColor?) -> Bool {
    guard let cor else { return true }
    return cor.alpha <= 0
}

// MARK: - ShapeMarkup

public struct ShapeMarkup: Markup, Identifiable {
    public var id: MarkupID<ShapeMarkup>

    public init(configuration: ShapeConfiguration, frame: CGRect, rotation: CGFloat = 0.0) {
        self.init(shape: ShapeMarkup.Shape(configurationType: configuration.type), frame: frame, rotation: rotation,
                  fillColor: configuration.fillColor, strokeColor: configuration.strokeColor,
                  lineWidth: configuration.lineWidth)
    }

    public init(shape: ShapeMarkup.Shape, frame: CGRect, rotation: CGFloat = 0.0, fillColor: CGColor? = nil,
                strokeColor: CGColor? = nil, lineWidth: CGFloat = 1.0, opacity: CGFloat = 1.0,
                startLineMarker: ShapeMarkup.LineMarker = .none, endLineMarker: ShapeMarkup.LineMarker = .none,
                attributedText: AttributedString = Foundation.AttributedString(),
                allowedInteractions: MarkupInteractions = .all, autoresizing: MarkupAutoresizing = [],
                id: MarkupID<ShapeMarkup> = MarkupID()) {
        self.id = id
        self.shape = shape
        self.frame = frame
        self.rotation = rotation
        self.fillColor = fillColor
        self.strokeColor = strokeColor
        self.lineWidth = lineWidth
        self.opacity = opacity
        self.startLineMarker = startLineMarker
        self.endLineMarker = endLineMarker
        self.attributedText = attributedText
        self.allowedInteractions = allowedInteractions
        self.autoresizing = autoresizing
    }

    public var frame: CGRect
    public var rotation: CGFloat
    public var fillColor: CGColor?
    public var strokeColor: CGColor?
    public var lineWidth: CGFloat
    public var opacity: CGFloat
    /// A forma no quadrado unitário (o quadro estica até o tamanho do elemento).
    public var shape: ShapeMarkup.Shape

    /// A forma com as medidas em pontos.
    /// A forma em unidades do quadro: as medidas da forma unitária vezes o menor lado do quadro.
    public var shapeScaled: ShapeMarkup.Shape {
        get { shape.escalada(por: Swift.min(frame.width, frame.height)) }
        set {
            let lado = Swift.min(frame.width, frame.height)
            shape = lado > 0 ? newValue.escalada(por: 1 / lado) : newValue
        }
    }

    public enum LineMarker: Sendable {
        case none
        case arrow
    }

    public var startLineMarker: ShapeMarkup.LineMarker
    public var endLineMarker: ShapeMarkup.LineMarker
    /// O texto dentro da forma (as caixas de texto são retângulos com texto).
    public var attributedText: AttributedString
    public var autoresizing: MarkupAutoresizing
    public var allowedInteractions: MarkupInteractions

    public var elementID: MarkupOrderedSet.ElementID { .shape(id) }

    /// O caminho no espaço da anotação (já no quadro e girado).
    internal var caminhoNoQuadro: CGPath {
        var t = pkTransformacaoDoQuadro(frame, rotation)
        return shape.path.copy(using: &t) ?? shape.path
    }

    public var renderFrame: CGRect {
        let caixa = lineWidth > 0 ? caminhoNoQuadro.boundingBoxOfPath : pkQuadroGirado(frame, rotation)
        let base = caixa.isNull ? pkQuadroGirado(frame, rotation) : caixa
        return lineWidth > 0 ? base.insetBy(dx: -lineWidth / 2, dy: -lineWidth / 2) : base
    }

    public var featureSet: FeatureSet {
        var f = Set<FeatureSet.Feature>()
        if !pkCorTransparente(fillColor) { f.insert(.shapeFills) }
        if !pkCorTransparente(strokeColor) { f.insert(.shapeStrokes) }
        if opacity < 1 { f.insert(.shapeOpacity) }
        if !attributedText.characters.isEmpty { f.insert(.text) }
        var marcadores: FeatureSet.LineMarkerPositions = []
        if shape.supportsLineMarkers {
            let n = (startLineMarker == .arrow ? 1 : 0) + (endLineMarker == .arrow ? 1 : 0)
            marcadores = n == 0 ? .plain : (n == 1 ? .single : .double)
        }
        return FeatureSet(contentVersion: .version1, shapes: [shape.configurationType], features: f,
                          lineMarkerPositions: marcadores)
    }

    /// Tira o que o conjunto de recursos não aceita (preenchimento, traço, opacidade, texto, marcadores). Devolve se
    /// algo mudou; o tipo da forma em si fica (quem tira a forma inteira é o PaperMarkup).
    public mutating func removeContentUnsupported(by featureSet: FeatureSet) -> Bool {
        var mudou = false
        if fillColor != nil && !featureSet.contains(.shapeFills) { fillColor = nil; mudou = true }
        if strokeColor != nil && !featureSet.contains(.shapeStrokes) { strokeColor = nil; mudou = true }
        if opacity != 1 && !featureSet.contains(.shapeOpacity) { opacity = 1; mudou = true }
        if !attributedText.characters.isEmpty && !featureSet.contains(.text) {
            attributedText = AttributedString(); mudou = true
        }
        if shape.supportsLineMarkers {
            let pos = featureSet.lineMarkerPositions
            if startLineMarker == .arrow && endLineMarker == .arrow && !pos.contains(.double) {
                startLineMarker = .none; mudou = true
            }
            if (startLineMarker == .arrow) != (endLineMarker == .arrow) && !pos.contains(.single) {
                startLineMarker = .none; endLineMarker = .none; mudou = true
            }
        }
        return mudou
    }

    public typealias ID = MarkupID<ShapeMarkup>
}

extension ShapeMarkup.LineMarker: Equatable {}
extension ShapeMarkup.LineMarker: Hashable {}

// MARK: - ImageMarkup

public struct ImageMarkup: Markup, Identifiable {
    public var id: MarkupID<ImageMarkup>
    internal var imagem: CGImage?

    public init(image: CGImage, frame: CGRect, rotation: CGFloat = 0.0, orientation: CGImagePropertyOrientation = .up,
                opacity: CGFloat = 1.0, contentsBounds: CGRect = CGRect(x: 0, y: 0, width: 1, height: 1),
                accessibilityDescription: String? = nil, allowedInteractions: MarkupInteractions = .all,
                id: MarkupID<ImageMarkup> = MarkupID()) {
        self.id = id
        self.imagem = image
        self.frame = frame
        self.rotation = rotation
        self.orientation = orientation
        self.opacity = opacity
        self.contentsBounds = contentsBounds
        self.accessibilityDescription = accessibilityDescription
        self.allowedInteractions = allowedInteractions
    }

    /// Falha quando a NSImage não tem uma representação em bitmap (CGImage).
    public init?(image: NSImage, frame: CGRect, rotation: CGFloat = 0.0, opacity: CGFloat = 1.0,
                 contentsBounds: CGRect = CGRect(x: 0, y: 0, width: 1, height: 1), accessibilityDescription: String? = nil,
                 allowedInteractions: MarkupInteractions = .all, id: MarkupID<ImageMarkup> = MarkupID()) {
        guard let cg = image.cgImage(forProposedRect: nil, context: nil, hints: nil) else { return nil }
        self.init(image: cg, frame: frame, rotation: rotation, orientation: .up, opacity: opacity,
                  contentsBounds: contentsBounds, accessibilityDescription: accessibilityDescription,
                  allowedInteractions: allowedInteractions, id: id)
    }

    public var frame: CGRect
    public var renderFrame: CGRect { pkQuadroGirado(frame, rotation) }
    public var rotation: CGFloat

    public var image: CGImage? {
        get async { imagem }
    }

    /// Troca a imagem pela do arquivo (qualquer formato que o ImageIO lê).
    public mutating func replaceImage(with url: URL) throws {
        guard let fonte = pk_CGImageSourceCreateWithURL(url as CFURL, nil) else {
            throw CocoaError(.fileReadNoSuchFile, userInfo: ["NSURL": url])
        }
        guard let nova = pk_CGImageSourceCreateImageAtIndex(fonte, 0, nil) else {
            throw CocoaError(.fileReadCorruptFile, userInfo: ["NSURL": url])
        }
        imagem = nova
    }

    public mutating func replaceImage(with image: CGImage) { imagem = image }

    public var opacity: CGFloat
    /// A parte da imagem que aparece (recorte), em frações do tamanho dela.
    public var contentsBounds: CGRect
    public var orientation: CGImagePropertyOrientation
    public var accessibilityDescription: String?

    public var elementID: MarkupOrderedSet.ElementID { .image(id) }

    public var featureSet: FeatureSet {
        var f: Set<FeatureSet.Feature> = [.images]
        if opacity < 1 { f.insert(.shapeOpacity) }
        return FeatureSet(contentVersion: .version1, shapes: [], features: f, lineMarkerPositions: [])
    }

    public mutating func removeContentUnsupported(by featureSet: FeatureSet) -> Bool {
        if opacity != 1 && !featureSet.contains(.shapeOpacity) { opacity = 1; return true }
        return false
    }

    public var allowedInteractions: MarkupInteractions

    public typealias ID = MarkupID<ImageMarkup>
}

// MARK: - LinkMarkup

public struct LinkMarkup: Markup, Identifiable {
    public var id: MarkupID<LinkMarkup>

    public init(url: URL, frame: CGRect, allowedInteractions: MarkupInteractions = .all, id: MarkupID<LinkMarkup> = MarkupID()) {
        self.id = id
        self.url = url
        self.frame = frame
        self.rotation = 0
        self.allowedInteractions = allowedInteractions
    }

    public var url: URL
    public var elementID: MarkupOrderedSet.ElementID { .link(id) }
    public var renderFrame: CGRect { pkQuadroGirado(frame, rotation) }

    public var featureSet: FeatureSet {
        FeatureSet(contentVersion: .version1, shapes: [], features: [.links], lineMarkerPositions: [])
    }

    /// Um link não tem partes opcionais: ou o formato aceita links, ou o PaperMarkup tira o elemento inteiro.
    public mutating func removeContentUnsupported(by featureSet: FeatureSet) -> Bool { false }

    public var frame: CGRect
    public var rotation: CGFloat
    public var allowedInteractions: MarkupInteractions

    public typealias ID = MarkupID<LinkMarkup>
}

// MARK: - LoupeMarkup

public struct LoupeMarkup: Markup, Identifiable {
    public var id: MarkupID<LoupeMarkup>

    /// Sem cor, o contorno da lupa é preto com 50% de opacidade, como no macOS.
    public init(frame: CGRect, magnification: CGFloat = 1.5, strokeColor: CGColor? = nil, lineWidth: CGFloat = 2.0,
                allowedInteractions: MarkupInteractions = .all, id: MarkupID<LoupeMarkup> = MarkupID()) {
        self.id = id
        self.frame = frame
        self.rotation = 0
        self.magnification = magnification
        self.strokeColor = strokeColor ?? CGColor(srgbRed: 0, green: 0, blue: 0, alpha: 0.5)
        self.lineWidth = lineWidth
        self.allowedInteractions = allowedInteractions
    }

    public var magnification: CGFloat
    public var strokeColor: CGColor?
    public var lineWidth: CGFloat
    public var elementID: MarkupOrderedSet.ElementID { .loupe(id) }
    public var renderFrame: CGRect { pkQuadroGirado(frame, rotation) }

    public var featureSet: FeatureSet {
        FeatureSet(contentVersion: .version1, shapes: [], features: [.loupes], lineMarkerPositions: [])
    }

    public mutating func removeContentUnsupported(by featureSet: FeatureSet) -> Bool { false }

    public var frame: CGRect
    public var rotation: CGFloat
    public var allowedInteractions: MarkupInteractions

    public typealias ID = MarkupID<LoupeMarkup>
}
