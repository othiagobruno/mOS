// mOS — PencilKit em Swift, parte 4: o desenho (PKDrawing): os traços, os limites, os transforms, a borracha por
// caminho, o desenho em imagem e num CGContext, e a serialização.
//
// Serialização: o dataRepresentation() grava todos os dados do desenho (tinta, cor sRGB, transform, máscara, semente,
// ids, estado de renderização e todos os pontos de controle com todas as grandezas) num formato binário do mOS, com
// cabeçalho próprio ("mPKD" e a versão), que o init(data:) lê de volta sem perda. O "Apple Drawing Format" que o
// PencilKit do macOS grava (cabeçalho "wrd\u{F0}") não é documentado: um dado nesse formato, ou corrompido, dá o mesmo
// erro do macOS (NSCocoaErrorDomain 3, "Apple Drawing Format data is malformed."). O Codable grava o mesmo dado num
// único valor, como o macOS (o JSON é a string base64 do dataRepresentation()).
//
// Desenho: cada traço vira segmentos com a largura e a opacidade dos pontos interpolados ao longo do caminho, com pontas
// redondas, na cor da tinta, com o transform e a máscara do traço. A opacidade da tinta segue o material: o marca-texto
// e a aquarela são translúcidos, o lápis e o giz de cera um pouco; as canetas são opacas.
import Foundation
import CoreGraphics
import AppKit

public struct PKDrawing: Sendable {
    internal var _tracos: [PKStroke]

    public init() { _tracos = [] }

    public init(data: Data) throws {
        guard let t = _PKLeitor.desenho(data) else {
            throw CocoaError(CocoaError.Code(rawValue: 3), userInfo: ["NSLocalizedDescription": "Apple Drawing Format data is malformed."])
        }
        _tracos = t
    }

    public func dataRepresentation() -> Data { _PKEscritor.desenho(_tracos) }

    /// A união dos limites de renderização dos traços; sem traços, CGRect.null (como o macOS: inf, inf, 0, 0).
    public var bounds: CGRect {
        var r = CGRect.null
        for s in _tracos { r = r.union(s.renderBounds) }
        return r
    }

    public func image(from rect: CGRect, scale: CGFloat) -> NSImage {
        let esc = scale > 0 ? scale : 1
        let r = rect.standardized
        let w = Swift.max(1, Int((r.width * esc).rounded(.up))), h = Swift.max(1, Int((r.height * esc).rounded(.up)))
        guard !r.isNull, !r.isInfinite, r.width > 0, r.height > 0,
              let ctx = pkd_bitmapContext(nil, w, h, 8, w * 4, CGColorSpaceCreateDeviceRGB()?.takeRetainedValue(), 1 /* premultiplied last */) else {
            return NSImage(size: CGSize(width: Swift.max(r.width, 0), height: Swift.max(r.height, 0)))
        }
        // o desenho tem y para baixo; o bitmap do CG tem y para cima
        pkd_concat(ctx, CGAffineTransform(a: esc, b: 0, c: 0, d: -esc, tx: -r.minX * esc, ty: r.maxY * esc))
        _pkDesenha(_tracos, em: ctx, area: r, escuro: false)
        guard let img = pkd_image(ctx) else { return NSImage(size: r.size) }
        return NSImage(cgImage: img, size: r.size)
    }

    public mutating func transform(using transform: CGAffineTransform) {
        for i in _tracos.indices { _tracos[i].transform = _tracos[i].transform.concatenating(transform) }
    }

    public func transformed(using transform: CGAffineTransform) -> PKDrawing {
        var d = self
        d.transform(using: transform)
        return d
    }

    public mutating func append(_ toAppend: PKDrawing) { _tracos.append(contentsOf: toAppend._tracos) }

    public func appending(_ toAppend: PKDrawing) -> PKDrawing {
        var d = self
        d.append(toAppend)
        return d
    }

    /// Apaga o que o caminho da borracha (com o tamanho dos pontos dele como diâmetro) toca: cada traço atingido é
    /// partido nos trechos que sobram. Com máscara, a borracha só vale dentro dela. O transform leva a borracha e a
    /// máscara para o espaço do desenho.
    public mutating func erasePath(_ eraserPath: PKStrokePath, mask: NSBezierPath? = nil, transform: CGAffineTransform = .identity) {
        _tracos = _pkApaga(_tracos, eraserPath, mask, transform)
    }

    public func erasingPath(_ eraserPath: PKStrokePath, mask: NSBezierPath? = nil, transform: CGAffineTransform = .identity) -> PKDrawing {
        var d = self
        d._tracos = _pkApaga(_tracos, eraserPath, mask, transform)
        return d
    }

    public var requiredContentVersion: PKContentVersion {
        var v = PKContentVersion.version1
        for s in _tracos where s.requiredContentVersion.rawValue > v.rawValue { v = s.requiredContentVersion }
        return v
    }
}

extension PKDrawing {
    public init<S>(strokes: S) where S: Sequence, S.Element == PKStroke {
        _tracos = Array(strokes)
    }

    public var strokes: [PKStroke] {
        get { _tracos }
        set { _tracos = newValue }
    }
}

extension PKDrawing: Equatable {
    /// Dois desenhos são iguais quando têm os mesmos traços com os mesmos dados.
    public static func == (a: PKDrawing, b: PKDrawing) -> Bool {
        a._tracos.count == b._tracos.count && a.dataRepresentation() == b.dataRepresentation()
    }
}

extension PKDrawing: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        try self.init(data: try c.decode(Data.self))
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(dataRepresentation())
    }
}

extension PKDrawing {
    /// Desenha a área sourceRect do desenho no retângulo frame do contexto. Com darkUserInterfaceStyle, as cores das
    /// tintas trocam a luminosidade e guardam o matiz (o preto vira branco), como na tela escura do macOS.
    public func draw(in cgContext: CGContext, frame: CGRect, from sourceRect: CGRect, darkUserInterfaceStyle: Bool = false) async {
        let src = sourceRect.standardized, dst = frame.standardized
        guard src.width > 0, src.height > 0, dst.width > 0, dst.height > 0 else { return }
        let sx = dst.width / src.width, sy = dst.height / src.height
        pkd_save(cgContext)
        pkd_clipRect(cgContext, dst)
        pkd_concat(cgContext, CGAffineTransform(a: sx, b: 0, c: 0, d: -sy, tx: dst.minX - src.minX * sx, ty: dst.maxY + src.minY * sy))
        _pkDesenha(_tracos, em: cgContext, area: src, escuro: darkUserInterfaceStyle)
        pkd_restore(cgContext)
    }
}

// MARK: - desenho

/// A opacidade do material da tinta.
internal func _pkOpacidade(_ t: PKInkingTool.InkType) -> CGFloat {
    switch t {
    case .marker: return 0.6
    case .watercolor: return 0.35
    case .pencil: return 0.8
    case .crayon: return 0.85
    default: return 1
    }
}

/// A cor na tela escura: soma 1 − max − min a cada componente (a luminosidade HSL vira 1 − L, matiz e saturação ficam).
internal func _pkCorEscura(_ c: NSColor) -> NSColor {
    let (r, g, b, a) = _pkRGBA(c)
    let d = 1 - Swift.max(r, g, b) - Swift.min(r, g, b)
    return NSColor(srgbRed: Swift.min(Swift.max(r + d, 0), 1), green: Swift.min(Swift.max(g + d, 0), 1),
                   blue: Swift.min(Swift.max(b + d, 0), 1), alpha: a)
}

internal func _pkDesenha(_ tracos: [PKStroke], em ctx: CGContext, area: CGRect, escuro: Bool) {
    for s in tracos {
        let rb = s.renderBounds
        if !rb.isNull && !area.isNull && !rb.intersects(area) { continue }
        let n = s.path._pontos.count
        if n == 0 { continue }
        pkd_save(ctx)
        pkd_concat(ctx, s.transform)
        if let m = s.mask {
            pkd_beginPath(ctx)
            pkd_addPath(ctx, m.cgPath)
            pkd_clip(ctx)
        }
        let cor = escuro ? _pkCorEscura(s.ink.color) : s.ink.color
        pkd_setStroke(ctx, cor.cgColor)
        pkd_setFill(ctx, cor.cgColor)
        pkd_setLineCap(ctx, .round)
        pkd_setLineJoin(ctx, .round)
        let base = _pkOpacidade(s.ink.inkType)
        if n == 1 {
            let p = s.path._pontos[0]
            let w = Swift.max(p.size.width, 0.5), h = Swift.max(p.size.height, 0.5)
            pkd_setAlpha(ctx, base * p.opacity)
            pkd_fillEllipse(ctx, CGRect(x: p.location.x - w / 2, y: p.location.y - h / 2, width: w, height: h))
            pkd_restore(ctx)
            continue
        }
        var menor = CGFloat.infinity
        for p in s.path._pontos { menor = Swift.min(menor, Swift.max(p.size.width, 0.1)) }
        let passo = Swift.max(0.5, menor / 2)
        var ant: PKStrokePoint? = nil
        for p in s.path.interpolatedPoints(by: .distance(passo)) {
            if let a = ant {
                let marca = s.ink.inkType == .marker
                let w = marca ? (a.size.height + p.size.height) / 2 : (a.size.width + p.size.width) / 2
                pkd_setLineWidth(ctx, Swift.max(w, 0.1))
                pkd_setAlpha(ctx, base * Swift.min(Swift.max((a.opacity + p.opacity) / 2, 0), 1))
                pkd_beginPath(ctx)
                pkd_move(ctx, a.location.x, a.location.y)
                pkd_line(ctx, p.location.x, p.location.y)
                pkd_strokePath(ctx)
            }
            ant = p
        }
        pkd_restore(ctx)
    }
}

// MARK: - borracha

internal func _pkApaga(_ tracos: [PKStroke], _ borracha: PKStrokePath, _ mascara: NSBezierPath?, _ tf: CGAffineTransform) -> [PKStroke] {
    // a borracha como círculos (centro e raio) no espaço do desenho
    var circulos: [(CGPoint, CGFloat)] = []
    let escB = (Swift.abs(tf.a * tf.d - tf.b * tf.c)).squareRoot()
    if borracha._pontos.count == 1 {
        let p = borracha._pontos[0]
        circulos.append((p.location.applying(tf), Swift.max(p.size.width, p.size.height) * escB / 2))
    } else if borracha._pontos.count > 1 {
        for p in borracha.interpolatedPoints(by: .distance(1)) {
            circulos.append((p.location.applying(tf), Swift.max(p.size.width, p.size.height) * escB / 2))
        }
    }
    if circulos.isEmpty { return tracos }
    let mascaraCG = mascara?.cgPath
    var caixa = CGRect.null
    for (c, r) in circulos { caixa = caixa.union(CGRect(x: c.x - r, y: c.y - r, width: 2 * r, height: 2 * r)) }

    var out: [PKStroke] = []
    for s in tracos {
        let n = s.path._pontos.count
        if n == 0 || !s.renderBounds.intersects(caixa) { out.append(s); continue }
        let escT = (Swift.abs(s.transform.a * s.transform.d - s.transform.b * s.transform.c)).squareRoot()
        let fim = CGFloat(n - 1)
        let passo: CGFloat = n == 1 ? 1 : 1.0 / 16
        func apagado(_ t: CGFloat) -> Bool {
            let p = s.path.interpolatedPoint(at: t)
            let q = p.location.applying(s.transform)
            let meio = Swift.max(p.size.width, p.size.height) * escT / 2
            for (c, r) in circulos where _pkDist(c, q) <= r + meio {
                if let m = mascaraCG, !CGPathContainsPoint(m, nil, q.applying(tf.inverted()), false) { continue }
                return true
            }
            return false
        }
        // as faixas do parâmetro que sobram
        var faixas: [ClosedRange<CGFloat>] = []
        var ini: CGFloat? = nil
        var t: CGFloat = 0
        var algum = false
        while true {
            let some = apagado(t)
            if some { algum = true }
            if !some, ini == nil { ini = t }
            if some, let i = ini { if t - passo > i { faixas.append(i...(t - passo)) }; ini = nil }
            if t >= fim { break }
            t = Swift.min(t + passo, fim)
        }
        if let i = ini, fim >= i { faixas.append(i...fim) }
        if !algum { out.append(s); continue }
        for f in faixas where f.upperBound > f.lowerBound || n == 1 {
            var p = s
            p.path = PKStrokePath(controlPoints: _pkTrecho(s.path, f), creationDate: s.path._data)
            p._id = UUID()
            if p.path._pontos.count > 0 { out.append(p) }
        }
    }
    return out
}

// MARK: - serialização (formato do mOS)

private enum _PKFormato {
    static let magica: [UInt8] = [0x6D, 0x50, 0x4B, 0x44]   // "mPKD"
    static let versao: UInt16 = 1
}

private struct _PKEscritor {
    var b: [UInt8] = []

    mutating func u8(_ v: UInt8) { b.append(v) }
    mutating func u16(_ v: UInt16) { b.append(UInt8(v & 0xFF)); b.append(UInt8(v >> 8)) }
    mutating func u32(_ v: UInt32) { for k in 0..<4 { b.append(UInt8((v >> (8 * UInt32(k))) & 0xFF)) } }
    mutating func f64(_ v: Double) { let x = v.bitPattern; for k in 0..<8 { b.append(UInt8((x >> (8 * UInt64(k))) & 0xFF)) } }
    mutating func uuid(_ u: UUID) { let t = u.uuid; withUnsafeBytes(of: t) { b.append(contentsOf: $0) } }
    mutating func texto(_ s: String) { let u = Array(s.utf8); u16(UInt16(Swift.min(u.count, 0xFFFF))); b.append(contentsOf: u.prefix(0xFFFF)) }

    mutating func caminhoCG(_ p: CGPath) {
        var els: [(UInt8, [CGPoint])] = []
        p.applyWithBlock { e in
            let el = e.pointee
            switch el.type {
            case .moveToPoint: els.append((0, [el.points[0]]))
            case .addLineToPoint: els.append((1, [el.points[0]]))
            case .addQuadCurveToPoint: els.append((2, [el.points[0], el.points[1]]))
            case .addCurveToPoint: els.append((3, [el.points[0], el.points[1], el.points[2]]))
            case .closeSubpath: els.append((4, []))
            @unknown default: break
            }
        }
        u32(UInt32(els.count))
        for (k, pts) in els { u8(k); for q in pts { f64(q.x); f64(q.y) } }
    }

    mutating func traco(_ s: PKStroke) {
        texto(s.ink.inkType.rawValue)
        let (r, g, bl, a) = _pkRGBA(s.ink.color)
        f64(r); f64(g); f64(bl); f64(a)
        let t = s.transform
        f64(t.a); f64(t.b); f64(t.c); f64(t.d); f64(t.tx); f64(t.ty)
        u32(s._semente)
        uuid(s._id)
        var flags: UInt8 = 0
        if s._grupo != nil { flags |= 1 }
        if s._estado != nil { flags |= 2 }
        if s._estado?.grainOffset != nil { flags |= 4 }
        if s.mask != nil { flags |= 8 }
        u8(flags)
        if let g = s._grupo { uuid(g) }
        if let go = s._estado?.grainOffset { f64(go.x); f64(go.y) }
        if let m = s.mask { caminhoCG(m.cgPath) }
        f64(s.path._data.timeIntervalSinceReferenceDate)
        uuid(s.path._id)
        u32(UInt32(s.path._pontos.count))
        for p in s.path._pontos {
            f64(p.location.x); f64(p.location.y); f64(p.timeOffset); f64(p.size.width); f64(p.size.height)
            f64(p.opacity); f64(p.force); f64(p.azimuth); f64(p.altitude); f64(p._escala); f64(p._limiar); f64(p._tremor)
        }
    }

    static func desenho(_ tracos: [PKStroke]) -> Data {
        var e = _PKEscritor()
        e.b.append(contentsOf: _PKFormato.magica)
        e.u16(_PKFormato.versao)
        e.u32(UInt32(tracos.count))
        for s in tracos { e.traco(s) }
        return Data(e.b)
    }
}

private struct _PKLeitor {
    let b: [UInt8]
    var i = 0
    var ok = true

    init(_ b: [UInt8]) { self.b = b }

    mutating func pega(_ n: Int) -> ArraySlice<UInt8>? {
        guard ok, n >= 0, i + n <= b.count else { ok = false; return nil }
        defer { i += n }
        return b[i..<(i + n)]
    }
    mutating func u8() -> UInt8 { pega(1)?.first ?? 0 }
    mutating func u16() -> UInt16 { guard let s = pega(2) else { return 0 }; return UInt16(s[s.startIndex]) | UInt16(s[s.startIndex + 1]) << 8 }
    mutating func u32() -> UInt32 {
        guard let s = pega(4) else { return 0 }
        var v: UInt32 = 0
        for (k, x) in s.enumerated() { v |= UInt32(x) << (8 * UInt32(k)) }
        return v
    }
    mutating func f64() -> Double {
        guard let s = pega(8) else { return 0 }
        var v: UInt64 = 0
        for (k, x) in s.enumerated() { v |= UInt64(x) << (8 * UInt64(k)) }
        return Double(bitPattern: v)
    }
    mutating func uuid() -> UUID {
        guard let s = pega(16) else { return UUID() }
        let a = Array(s)
        return UUID(uuid: (a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15]))
    }
    mutating func texto() -> String { let n = Int(u16()); guard let s = pega(n) else { return "" }; return String(decoding: s, as: UTF8.self) }
    mutating func ponto() -> CGPoint { let x = f64(); let y = f64(); return CGPoint(x: x, y: y) }

    mutating func caminhoCG() -> CGPath? {
        let n = Int(u32())
        guard ok, n <= b.count else { ok = false; return nil }
        let p = CGMutablePath()
        for _ in 0..<n {
            switch u8() {
            case 0: p.move(to: ponto())
            case 1: p.addLine(to: ponto())
            case 2: let c = ponto(); p.addQuadCurve(to: ponto(), control: c)
            case 3: let c1 = ponto(); let c2 = ponto(); p.addCurve(to: ponto(), control1: c1, control2: c2)
            case 4: p.closeSubpath()
            default: ok = false; return nil
            }
        }
        return ok ? p : nil
    }

    mutating func traco() -> PKStroke? {
        guard let tipo = PKInkingTool.InkType(rawValue: texto()) else { ok = false; return nil }
        let r = f64(), g = f64(), bl = f64(), a = f64()
        let t = CGAffineTransform(a: f64(), b: f64(), c: f64(), d: f64(), tx: f64(), ty: f64())
        let semente = u32()
        let id = uuid()
        let flags = u8()
        let grupo: UUID? = (flags & 1) != 0 ? uuid() : nil
        var estado: PKStroke.RenderState? = nil
        if (flags & 2) != 0 {
            estado = PKStroke.RenderState(grainOffset: (flags & 4) != 0 ? ponto() : nil)
        }
        var mascara: NSBezierPath? = nil
        if (flags & 8) != 0 {
            guard let m = caminhoCG() else { return nil }
            mascara = NSBezierPath(cgPath: m)
        }
        let data = Date(timeIntervalSinceReferenceDate: f64())
        let idc = uuid()
        let np = Int(u32())
        guard ok, np <= b.count / 96 + 1 else { ok = false; return nil }
        var pts: [PKStrokePoint] = []
        pts.reserveCapacity(np)
        for _ in 0..<np {
            let l = ponto(), to = f64(), w = f64(), h = f64(), op = f64(), fo = f64(), az = f64(), al = f64()
            let es = f64(), li = f64(), tr = f64()
            pts.append(PKStrokePoint(location: l, timeOffset: to, size: CGSize(width: w, height: h), opacity: op, force: fo,
                                     azimuth: az, altitude: al, secondaryScale: es, threshold: li, lateralJitter: tr))
        }
        guard ok else { return nil }
        let cor = NSColor(srgbRed: r, green: g, blue: bl, alpha: a)
        return PKStroke(ink: PKInk(tipo, color: cor), path: PKStrokePath(controlPoints: pts, creationDate: data, id: idc),
                        transform: t, mask: mascara, randomSeed: semente, id: id, renderGroupID: grupo, renderState: estado)
    }

    static func desenho(_ d: Data) -> [PKStroke]? {
        var l = _PKLeitor([UInt8](d))
        guard let m = l.pega(4), Array(m) == _PKFormato.magica else { return nil }
        let v = l.u16()
        guard v >= 1, v <= _PKFormato.versao else { return nil }
        let n = Int(l.u32())
        guard l.ok, n <= d.count else { return nil }
        var out: [PKStroke] = []
        out.reserveCapacity(n)
        for _ in 0..<n {
            guard let s = l.traco() else { return nil }
            out.append(s)
        }
        return l.ok ? out : nil
    }
}
