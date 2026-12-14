// mOS — PaperKit (onda 8): PaperMarkup, o documento de anotação (os elementos sobre uma área), com a gravação em
// dados, o desenho num CGContext e as inserções que a barra de ferramentas usa.
//
// Formato dos dados: começa com "%PPK", como o do macOS, seguido da marca "mOS1" e de um JSON com os elementos. O
// macOS grava o conteúdo num banco CRDT (o framework privado Coherence) que o mOS não lê: um arquivo assim tem o
// cabeçalho certo e dá MarkupError.malformedData; dados sem "%PPK" dão MarkupError.incorrectFormat.
//
// O desenho usa o mesmo sistema de coordenadas do CGContext (sem inverter o eixo y), com a área (bounds) esticada até o
// retângulo pedido; a cor de fundo não é pintada pelo draw(in:frame:options:), como no macOS.

import Foundation
import CoreGraphics
import AppKit

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
public struct PaperMarkup: Sendable, Equatable {
    internal var identificador: MarkupID<PaperMarkup>
    internal var area: CGRect
    internal var fundo: CGColor?
    internal var conjunto: MarkupOrderedSet

    public static func == (lhs: PaperMarkup, rhs: PaperMarkup) -> Bool {
        guard lhs.area == rhs.area, pkMesmaCor(lhs.fundo, rhs.fundo), lhs.conjunto.count == rhs.conjunto.count else {
            return false
        }
        return (try? lhs.codificado()) == (try? rhs.codificado())
    }

    public init(dataRepresentation: Data) throws {
        let magica = Array("%PPK".utf8), nossa = Array("mOS1".utf8)
        guard dataRepresentation.count >= magica.count, Array(dataRepresentation.prefix(magica.count)) == magica else {
            throw MarkupError.incorrectFormat
        }
        let corpo = dataRepresentation.dropFirst(magica.count)
        guard corpo.count >= nossa.count, Array(corpo.prefix(nossa.count)) == nossa else {
            throw MarkupError.malformedData
        }
        let doc: PKDocumentoCodificado
        do {
            doc = try JSONDecoder().decode(PKDocumentoCodificado.self, from: Data(corpo.dropFirst(nossa.count)))
        } catch {
            throw MarkupError.malformedData
        }
        guard doc.versao <= FeatureSet.ContentVersion.latest.rawValue else { throw MarkupError.incompatibleFormatTooNew }
        identificador = MarkupID<PaperMarkup>(bruto: doc.id)
        area = doc.area.cgRect
        fundo = doc.fundo?.cgColor
        conjunto = MarkupOrderedSet()
        for e in doc.elementos { if let m = e.elemento { conjunto.append(m) } }
    }

    public init(bounds: CGRect) {
        identificador = MarkupID<PaperMarkup>(bruto: MarkupID<PaperMarkup>.novo())
        area = bounds
        fundo = nil
        conjunto = MarkupOrderedSet()
    }

    internal func codificado() throws -> Data {
        let doc = PKDocumentoCodificado(versao: featureSet.contentVersion.rawValue, id: identificador.rawValue,
                                        area: PKRetangulo(area), fundo: fundo.map { PKCor($0) },
                                        elementos: conjunto.compactMap { PKElementoCodificado($0) })
        let enc = JSONEncoder()
        enc.outputFormatting = [.sortedKeys]
        return try enc.encode(doc)
    }

    public func dataRepresentation() async throws -> Data {
        var d = Data("%PPK".utf8)
        d.append(contentsOf: Array("mOS1".utf8))
        d.append(try codificado())
        return d
    }

    /// O texto da anotação para a busca (Spotlight): o texto das formas, uma linha por elemento.
    public var indexableContent: String? {
        get async {
            let textos = conjunto.compactMap { ($0 as? ShapeMarkup).map { String($0.attributedText.characters) } }
            guard !textos.isEmpty else { return nil }
            return textos.joined(separator: "\n")
        }
    }

    public var bounds: CGRect {
        get { area }
        set { area = newValue }
    }

    /// A união dos renderFrame dos elementos (CGRect.null sem elementos).
    public var contentsRenderFrame: CGRect {
        conjunto.reduce(CGRect.null) { $0.union($1.renderFrame) }
    }

    public func draw(in context: CGContext, frame: CGRect, options: RenderingOptions = RenderingOptions()) async {
        pkDesenhar(self, em: context, quadro: frame, opcoes: options)
    }

    public mutating func append(contentsOf other: PaperMarkup) {
        conjunto.append(contentsOf: other.conjunto)
    }

    public mutating func transformContent(_ transform: CGAffineTransform) {
        for i in conjunto.indices {
            var e = conjunto[i]
            e.applyTransform(transform)
            conjunto[i] = e
        }
    }

    public mutating func insertNewShape(configuration: ShapeConfiguration, frame: CGRect, rotation: CGFloat = 0) {
        conjunto.append(ShapeMarkup(configuration: configuration, frame: frame, rotation: rotation))
    }

    /// Uma linha de `start` a `end` (em coordenadas da anotação, com o quadro unitário na origem, como no macOS).
    public mutating func insertNewLine(configuration: ShapeConfiguration, from start: CGPoint, to end: CGPoint,
                                       startMarker lineStartMarker: Bool = false, endMarker lineEndMarker: Bool = false) {
        let forma = ShapeMarkup(shape: .line(start: start, end: end), frame: CGRect(x: 0, y: 0, width: 1, height: 1),
                                fillColor: nil, strokeColor: configuration.strokeColor ?? configuration.fillColor,
                                lineWidth: configuration.lineWidth,
                                startLineMarker: lineStartMarker ? .arrow : .none,
                                endLineMarker: lineEndMarker ? .arrow : .none)
        var linha = forma
        if case .line(let l) = linha.shape {
            linha.shape = .line(ShapeMarkup.Shape.Line(start: l.start, control: l.controleEfetivo, end: l.end))
        }
        conjunto.append(linha)
    }

    public mutating func insertNewTextbox(attributedText: NSAttributedString, frame: CGRect, rotation: CGFloat = 0) {
        insertNewTextbox(attributedText: AttributedString(attributedText.string as String), frame: frame, rotation: rotation)
    }

    public mutating func insertNewTextbox(attributedText: AttributedString, frame: CGRect, rotation: CGFloat = 0) {
        conjunto.append(ShapeMarkup(shape: .rectangle, frame: frame, rotation: rotation, fillColor: nil, strokeColor: nil,
                                    lineWidth: 0, attributedText: attributedText))
    }

    public mutating func insertNewImage(_ image: CGImage, frame: CGRect, rotation: CGFloat = 0) {
        conjunto.append(ImageMarkup(image: image, frame: frame, rotation: rotation))
    }

    /// A união dos recursos que os elementos usam.
    public var featureSet: FeatureSet {
        conjunto.reduce(FeatureSet.empty) { $0.union($1.featureSet) }
    }

    /// Tira os elementos e as partes que o conjunto de recursos não aceita.
    public mutating func removeContentUnsupported(by featureSet: FeatureSet) {
        conjunto.removeAll { e in
            if let s = e as? ShapeMarkup { return !featureSet.shapes.contains(s.shape.configurationType) }
            if e is ImageMarkup { return !featureSet.contains(.images) }
            if e is LinkMarkup { return !featureSet.contains(.links) }
            if e is LoupeMarkup { return !featureSet.contains(.loupes) }
            return false
        }
        for i in conjunto.indices {
            var e = conjunto[i]
            if e.removeContentUnsupported(by: featureSet) { conjunto[i] = e }
        }
    }
}

extension PaperMarkup: Identifiable {
    public var id: MarkupID<PaperMarkup> {
        get { identificador }
        set { identificador = newValue }
    }

    public var backgroundColor: CGColor? {
        get { fundo }
        set { fundo = newValue }
    }

    public var subelements: MarkupOrderedSet {
        get { conjunto }
        set { conjunto = newValue }
    }

    public typealias ID = MarkupID<PaperMarkup>
}

internal func pkMesmaCor(_ a: CGColor?, _ b: CGColor?) -> Bool {
    switch (a, b) {
    case (nil, nil): return true
    case let (x?, y?): return PKCor(x) == PKCor(y)
    default: return false
    }
}

// MARK: - Desenho

internal func pkDesenhar(_ m: PaperMarkup, em ctx: CGContext, quadro: CGRect, opcoes: RenderingOptions) {
    let b = m.area
    guard b.width > 0, b.height > 0, !quadro.isNull, !quadro.isEmpty else { return }
    ctx.saveGState()
    pk_clip(ctx, quadro)
    ctx.translateBy(x: quadro.minX, y: quadro.minY)
    ctx.scaleBy(x: quadro.width / b.width, y: quadro.height / b.height)
    ctx.translateBy(x: -b.minX, y: -b.minY)
    for e in m.conjunto {
        ctx.saveGState()
        if let s = e as? ShapeMarkup { pkDesenharForma(s, ctx, opcoes) }
        else if let i = e as? ImageMarkup { pkDesenharImagem(i, ctx) }
        else if let l = e as? LoupeMarkup { pkDesenharLupa(l, ctx) }
        ctx.restoreGState()
    }
    ctx.restoreGState()
}

/// No modo escuro, o preto e o branco puros trocam de lugar (como as cores adaptáveis do macOS nas anotações).
internal func pkCorParaModo(_ cor: CGColor, _ opcoes: RenderingOptions) -> CGColor {
    guard opcoes.darkUserInterfaceStyle else { return cor }
    let c = PKCor(cor)
    if c.r == c.g && c.g == c.b && (c.r == 0 || c.r == 1) {
        return CGColor(srgbRed: 1 - c.r, green: 1 - c.g, blue: 1 - c.b, alpha: c.a)
    }
    return cor
}

internal func pkDesenharForma(_ s: ShapeMarkup, _ ctx: CGContext, _ opcoes: RenderingOptions) {
    if s.opacity < 1 { pk_setAlpha(ctx, s.opacity) }
    let caminho = s.caminhoNoQuadro
    if let f = s.fillColor, !s.shape.supportsLineMarkers {
        pk_addPath(ctx, caminho)
        pk_setFill(ctx, pkCorParaModo(f, opcoes))
        ctx.fillPath(using: .winding)
    }
    if let t = s.strokeColor, s.lineWidth > 0 {
        pk_addPath(ctx, caminho)
        pk_setStroke(ctx, pkCorParaModo(t, opcoes))
        pk_setLineWidth(ctx, s.lineWidth)
        pk_setLineJoin(ctx, .round)
        pk_setLineCap(ctx, .round)
        pk_strokePath(ctx)
        if case .line(let l) = s.shape {
            let tr = pkTransformacaoDoQuadro(s.frame, s.rotation)
            let a = l.start.applying(tr), b = l.end.applying(tr), c = l.controleEfetivo.applying(tr)
            pk_setFill(ctx, pkCorParaModo(t, opcoes))
            if s.startLineMarker == .arrow { pkPontaDeSeta(ctx, ponta: a, de: c, espessura: s.lineWidth) }
            if s.endLineMarker == .arrow { pkPontaDeSeta(ctx, ponta: b, de: c, espessura: s.lineWidth) }
        }
    }
    let texto = String(s.attributedText.characters)
    if !texto.isEmpty { pkDesenharTexto(texto, ctx, s, opcoes) }
}

internal func pkPontaDeSeta(_ ctx: CGContext, ponta: CGPoint, de origem: CGPoint, espessura: CGFloat) {
    let ang = atan2(Double(ponta.y - origem.y), Double(ponta.x - origem.x))
    let tam = Double(Swift.max(espessura * 4, 8))
    let abertura = Double.pi / 7
    let p = CGMutablePath()
    p.move(to: ponta)
    p.addLine(to: CGPoint(x: ponta.x - CGFloat(tam * cos(ang - abertura)), y: ponta.y - CGFloat(tam * sin(ang - abertura))))
    p.addLine(to: CGPoint(x: ponta.x - CGFloat(tam * cos(ang + abertura)), y: ponta.y - CGFloat(tam * sin(ang + abertura))))
    p.closeSubpath()
    pk_addPath(ctx, p)
    ctx.fillPath(using: .winding)
}

internal func pkDesenharTexto(_ texto: String, _ ctx: CGContext, _ s: ShapeMarkup, _ opcoes: RenderingOptions) {
    let c = CGPoint(x: s.frame.midX, y: s.frame.midY)
    var t = CGAffineTransform(translationX: c.x, y: c.y)
    if s.rotation != 0 { t = t.rotated(by: s.rotation) }
    t = t.translatedBy(x: -c.x, y: -c.y)
    ctx.concatenate(t)
    pk_clip(ctx, s.frame)
    let cor = pkCorParaModo(s.strokeColor ?? CGColor(srgbRed: 0, green: 0, blue: 0, alpha: 1), opcoes)
    pk_setFill(ctx, cor)
    let corpo: CGFloat = 12
    var y = s.frame.maxY - corpo
    for linha in texto.split(separator: "\n", omittingEmptySubsequences: false) {
        guard y >= s.frame.minY - corpo else { break }
        let a = NSAttributedString(string: String(linha) as NSString)
        let l = pk_CTLineCreateWithAttributedString(a)
        ctx.textPosition = CGPoint(x: s.frame.minX + 2, y: y)
        pk_CTLineDraw(l, ctx)
        y -= corpo * 1.2
    }
}

internal func pkDesenharImagem(_ i: ImageMarkup, _ ctx: CGContext) {
    guard let img = i.imagem else { return }
    if i.opacity < 1 { pk_setAlpha(ctx, i.opacity) }
    ctx.concatenate(pkTransformacaoDoQuadro(i.frame, i.rotation))
    // o quadro unitário; o recorte (contentsBounds) escolhe a parte da imagem que o preenche
    pk_clip(ctx, CGRect(x: 0, y: 0, width: 1, height: 1))
    let cb = i.contentsBounds
    guard cb.width > 0, cb.height > 0 else { return }
    let destino = CGRect(x: -cb.minX / cb.width, y: -cb.minY / cb.height, width: 1 / cb.width, height: 1 / cb.height)
    ctx.draw(img, in: destino)
}

internal func pkDesenharLupa(_ l: LoupeMarkup, _ ctx: CGContext) {
    guard let cor = l.strokeColor, l.lineWidth > 0 else { return }
    let p = CGMutablePath()
    p.addEllipse(in: l.frame.insetBy(dx: l.lineWidth / 2, dy: l.lineWidth / 2))
    pk_addPath(ctx, p)
    pk_setStroke(ctx, cor)
    pk_setLineWidth(ctx, l.lineWidth)
    pk_strokePath(ctx)
}

// MARK: - Codificação interna

internal struct PKCor: Codable, Equatable {
    var r: CGFloat, g: CGFloat, b: CGFloat, a: CGFloat

    init(_ c: CGColor) {
        let comp = c.components ?? []
        switch comp.count {
        case 2: r = comp[0]; g = comp[0]; b = comp[0]; a = comp[1]
        case 4...: r = comp[0]; g = comp[1]; b = comp[2]; a = comp[3]
        default: r = 0; g = 0; b = 0; a = c.alpha
        }
    }

    var cgColor: CGColor { CGColor(srgbRed: r, green: g, blue: b, alpha: a) }
}

internal struct PKRetangulo: Codable {
    var x: CGFloat, y: CGFloat, w: CGFloat, h: CGFloat
    init(_ r: CGRect) { x = r.minX; y = r.minY; w = r.width; h = r.height }
    var cgRect: CGRect { CGRect(x: x, y: y, width: w, height: h) }
}

internal struct PKPonto: Codable {
    var x: CGFloat, y: CGFloat
    init(_ p: CGPoint) { x = p.x; y = p.y }
    var cgPoint: CGPoint { CGPoint(x: x, y: y) }
}

internal struct PKFormaCodificada: Codable {
    var tipo: String
    var raio: CGFloat?
    var a: PKPonto?, b: PKPonto?, c: PKPonto?
    var n: Int?
    var valor: CGFloat?

    init(_ s: ShapeMarkup.Shape) {
        switch s {
        case .rectangle(let r): tipo = "retangulo"; raio = r.cornerRadius
        case .ellipse: tipo = "elipse"
        case .line(let l): tipo = "linha"; a = PKPonto(l.start); b = PKPonto(l.end); c = l.control.map { PKPonto($0) }
        case .chatBubble(let q): tipo = "balao"; a = PKPonto(q.tailLocation); valor = q.tailAngle
        case .regularPolygon(let p): tipo = "poligono"; n = p.sides
        case .star(let e): tipo = "estrela"; n = e.points; valor = e.innerRadius
        case .arrowShape(let s): tipo = "seta"; a = PKPonto(s.cornerPoint)
        }
    }

    var forma: ShapeMarkup.Shape? {
        switch tipo {
        case "retangulo": return .rectangle(.init(cornerRadius: raio))
        case "elipse": return .ellipse(.init())
        case "linha":
            guard let a, let b else { return nil }
            return .line(.init(start: a.cgPoint, control: c?.cgPoint, end: b.cgPoint))
        case "balao":
            guard let a, let valor else { return nil }
            return .chatBubble(.init(tailLocation: a.cgPoint, tailAngle: valor))
        case "poligono": return n.map { .regularPolygon(.init(sides: $0)) }
        case "estrela":
            guard let n, let valor else { return nil }
            return .star(.init(points: n, innerRadius: valor))
        case "seta": return a.map { .arrowShape(.init(cornerPoint: $0.cgPoint)) }
        default: return nil
        }
    }
}

internal struct PKElementoCodificado: Codable {
    var tipo: String
    var id: Data
    var quadro: PKRetangulo
    var rotacao: CGFloat
    var interacoes: Int
    var forma: PKFormaCodificada?
    var preenchimento: PKCor?
    var traco: PKCor?
    var espessura: CGFloat?
    var opacidade: CGFloat?
    var marcadorInicio: Bool?
    var marcadorFim: Bool?
    var texto: String?
    var redimensionamento: Int?
    var png: Data?
    var orientacao: UInt32?
    var recorte: PKRetangulo?
    var descricao: String?
    var url: URL?
    var ampliacao: CGFloat?

    init?(_ e: any Markup) {
        id = Data(); quadro = PKRetangulo(e.frame); rotacao = e.rotation; interacoes = e.allowedInteractions.rawValue
        if let s = e as? ShapeMarkup {
            tipo = "forma"; id = s.id.rawValue; forma = PKFormaCodificada(s.shape)
            preenchimento = s.fillColor.map { PKCor($0) }; traco = s.strokeColor.map { PKCor($0) }
            espessura = s.lineWidth; opacidade = s.opacity
            marcadorInicio = s.startLineMarker == .arrow; marcadorFim = s.endLineMarker == .arrow
            texto = String(s.attributedText.characters); redimensionamento = s.autoresizing.rawValue
        } else if let i = e as? ImageMarkup {
            tipo = "imagem"; id = i.id.rawValue; opacidade = i.opacity; orientacao = i.orientation.rawValue
            recorte = PKRetangulo(i.contentsBounds); descricao = i.accessibilityDescription
            png = i.imagem.flatMap { pkPNG($0) }
        } else if let l = e as? LinkMarkup {
            tipo = "link"; id = l.id.rawValue; url = l.url
        } else if let l = e as? LoupeMarkup {
            tipo = "lupa"; id = l.id.rawValue; ampliacao = l.magnification; traco = l.strokeColor.map { PKCor($0) }
            espessura = l.lineWidth
        } else {
            return nil
        }
    }

    var elemento: (any Markup)? {
        let f = quadro.cgRect, inter = MarkupInteractions(rawValue: interacoes)
        switch tipo {
        case "forma":
            guard let s = forma?.forma else { return nil }
            return ShapeMarkup(shape: s, frame: f, rotation: rotacao, fillColor: preenchimento?.cgColor,
                               strokeColor: traco?.cgColor, lineWidth: espessura ?? 1, opacity: opacidade ?? 1,
                               startLineMarker: marcadorInicio == true ? .arrow : .none,
                               endLineMarker: marcadorFim == true ? .arrow : .none,
                               attributedText: AttributedString(texto ?? ""), allowedInteractions: inter,
                               autoresizing: MarkupAutoresizing(rawValue: redimensionamento ?? 0),
                               id: MarkupID(bruto: id))
        case "imagem":
            guard let png, let fonte = pk_CGImageSourceCreateWithData(png as CFData, nil),
                  let img = pk_CGImageSourceCreateImageAtIndex(fonte, 0, nil) else { return nil }
            return ImageMarkup(image: img, frame: f, rotation: rotacao,
                               orientation: CGImagePropertyOrientation(rawValue: orientacao ?? 1) ?? .up,
                               opacity: opacidade ?? 1, contentsBounds: recorte?.cgRect ?? CGRect(x: 0, y: 0, width: 1, height: 1),
                               accessibilityDescription: descricao, allowedInteractions: inter, id: MarkupID(bruto: id))
        case "link":
            guard let url else { return nil }
            var l = LinkMarkup(url: url, frame: f, allowedInteractions: inter, id: MarkupID(bruto: id))
            l.rotation = rotacao
            return l
        case "lupa":
            var l = LoupeMarkup(frame: f, magnification: ampliacao ?? 1.5, strokeColor: traco?.cgColor,
                                lineWidth: espessura ?? 2, allowedInteractions: inter, id: MarkupID(bruto: id))
            l.rotation = rotacao
            return l
        default:
            return nil
        }
    }
}

internal struct PKDocumentoCodificado: Codable {
    var versao: Int
    var id: Data
    var area: PKRetangulo
    var fundo: PKCor?
    var elementos: [PKElementoCodificado]
}

/// A imagem em PNG pelo ImageIO do libSystem.
internal func pkPNG(_ img: CGImage) -> Data? {
    guard let dados = CFDataCreateMutable(nil, 0),
          let destino = pk_CGImageDestinationCreateWithData(dados, "public.png" as CFString, 1, nil) else {
        return nil
    }
    pk_CGImageDestinationAddImage(destino, img, nil)
    guard pk_CGImageDestinationFinalize(destino), let p = CFDataGetBytePtr(dados) else { return nil }
    return Data(bytes: p, count: CFDataGetLength(dados))
}
