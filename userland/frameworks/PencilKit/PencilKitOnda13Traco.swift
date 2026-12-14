// mOS — PencilKit em Swift, parte 3: o traço (PKStroke), o estado de renderização e as extensões dos itens da barra
// de ferramentas (PKToolPickerInkingItem, PKToolPickerEraserItem). Os limites de renderização seguem os do macOS:
// a caixa do caminho interpolado, no espaço do desenho (depois do transform), crescida pela metade do maior tamanho de
// ponto e pela borda da tinta (caneta +1, lápis +2; o marca-texto é chanfrado: metade da altura na vertical e +2 na
// horizontal), cortada pela máscara.
import Foundation
import CoreGraphics
import AppKit
import ObjectiveC

public struct PKStroke: @unchecked Sendable {
    public init(ink: PKInk, path: PKStrokePath, transform: CGAffineTransform = .identity, mask: NSBezierPath? = nil) {
        self.init(ink: ink, path: path, transform: transform, mask: mask, randomSeed: UInt32.random(in: 0...UInt32.max),
                  id: UUID(), renderGroupID: nil, renderState: nil)
    }

    public init(ink: PKInk, path: PKStrokePath, transform: CGAffineTransform = .identity, mask: NSBezierPath? = nil,
                randomSeed: UInt32) {
        self.init(ink: ink, path: path, transform: transform, mask: mask, randomSeed: randomSeed, id: UUID(),
                  renderGroupID: nil, renderState: nil)
    }

    public init(ink: PKInk, path: PKStrokePath, transform: CGAffineTransform = .identity, mask: NSBezierPath? = nil,
                randomSeed: UInt32 = UInt32.random(in: 0...UInt32.max), id: UUID = UUID(), renderGroupID: UUID? = nil,
                renderState: PKStroke.RenderState? = nil) {
        self.ink = ink
        self.path = path
        self.transform = transform
        self.mask = mask
        self._semente = randomSeed
        self._id = id
        self._grupo = renderGroupID
        self._estado = renderState
    }

    public var ink: PKInk
    public var transform: CGAffineTransform
    public var path: PKStrokePath
    public var mask: NSBezierPath?
    internal var _semente: UInt32
    internal var _id: UUID
    internal var _grupo: UUID?
    internal var _estado: PKStroke.RenderState?

    /// A versão do formato que o traço exige é a da tinta (o macOS não sobe a versão por causa do renderState).
    public var requiredContentVersion: PKContentVersion { ink.requiredContentVersion }

    public var renderBounds: CGRect { _pkLimitesDoTraco(self) }

    /// As faixas do parâmetro do caminho que ficam dentro da máscara; sem máscara, o caminho inteiro.
    public var maskedPathRanges: [ClosedRange<CGFloat>] { _pkFaixasMascaradas(self) }

    public var randomSeed: UInt32 {
        get { _semente }
        set { _semente = newValue }
    }

    public var renderGroupID: UUID? {
        get { _grupo }
        set { _grupo = newValue }
    }

    public var renderState: PKStroke.RenderState? {
        get { _estado }
        set { _estado = newValue }
    }

    /// O traço só com o trecho do caminho na faixa, com a mesma tinta, transform, máscara e semente, e um id novo.
    public func substroke(range: ClosedRange<CGFloat>) -> PKStroke {
        var s = self
        s.path = path[range]
        s._id = UUID()
        return s
    }
}

extension PKStroke: Identifiable {
    public typealias ID = UUID
    public var id: UUID {
        get { _id }
        set { _id = newValue }
    }
}

extension PKStroke {
    /// O deslocamento do grão da textura da tinta (o lápis e o giz de cera), guardado com o traço para ele sair igual
    /// quando é redesenhado.
    public struct RenderState: Sendable, Codable, Equatable {
        public var grainOffset: CGPoint?

        public init(grainOffset: CGPoint? = nil) {
            self.grainOffset = grainOffset
        }

        public init(_ objcValue: PKStrokeRenderStateReference) {
            let g = objcValue.grainOffset
            self.grainOffset = g
        }

        private enum CodingKeys: String, CodingKey { case grainOffset }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            if let v = try c.decodeIfPresent([CGFloat].self, forKey: .grainOffset), v.count == 2 {
                self.grainOffset = CGPoint(x: v[0], y: v[1])
            } else {
                self.grainOffset = nil
            }
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            if let g = grainOffset { try c.encode([g.x, g.y], forKey: .grainOffset) }
        }

        public static func == (a: RenderState, b: RenderState) -> Bool { a.grainOffset == b.grainOffset }
    }
}

extension PKStrokeRenderStateReference {
    convenience public init(_ swiftValue: PKStroke.RenderState) {
        self.init()
        self.grainOffset = swiftValue.grainOffset ?? .zero
    }
}

// MARK: - itens da barra de ferramentas

/// A ferramenta Swift do item fica associada ao objeto ObjC (o init genérico do libSystem guarda só os argumentos).
nonisolated(unsafe) private var _pkChaveFerramenta: UInt8 = 0

private final class _PKCaixaFerramenta: NSObject {
    let ferramenta: Any
    init(_ f: Any) { self.ferramenta = f }
}

extension PKToolPickerInkingItem {
    convenience public init(type: PKInkingTool.InkType, color: NSColor? = nil, width: CGFloat? = nil, identifier: String? = nil) {
        self.init(type: type, color: color, width: width, azimuth: nil, identifier: identifier)
    }

    convenience public init(type: PKInkingTool.InkType, color: NSColor? = nil, width: CGFloat? = nil, azimuth: CGFloat? = nil,
                            identifier: String? = nil) {
        let f = PKInkingTool(type, color: color ?? NSColor.black, width: width, azimuth: azimuth ?? 0)
        self.init(__inkType: type.rawValue as NSString, color: f.color, width: f.width, azimuth: f._azimute,
                  identifier: (identifier ?? type.rawValue) as NSString)
        objc_setAssociatedObject(self, &_pkChaveFerramenta, _PKCaixaFerramenta(f), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }

    public var inkingTool: PKInkingTool {
        if let c = objc_getAssociatedObject(self, &_pkChaveFerramenta) as? _PKCaixaFerramenta, let f = c.ferramenta as? PKInkingTool {
            return f
        }
        let r: PKInkingToolReference? = self.__inkingTool
        if let r { return PKInkingTool._unconditionallyBridgeFromObjectiveC(r) }
        return PKInkingTool(.pen)
    }
}

extension PKToolPickerEraserItem {
    convenience public init(type: PKEraserTool.EraserType) {
        self.init(type: type, width: type.defaultWidth)
    }

    convenience public init(type: PKEraserTool.EraserType, width: CGFloat) {
        let f = PKEraserTool(type, width: width)
        self.init(__eraserType: __PKEraserType(rawValue: type._codigo) ?? .vector, width: f._largura)
        objc_setAssociatedObject(self, &_pkChaveFerramenta, _PKCaixaFerramenta(f), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }

    public var eraserTool: PKEraserTool {
        if let c = objc_getAssociatedObject(self, &_pkChaveFerramenta) as? _PKCaixaFerramenta, let f = c.ferramenta as? PKEraserTool {
            return f
        }
        let r: PKEraserToolReference? = self.__eraserTool
        if let r { return PKEraserTool._unconditionallyBridgeFromObjectiveC(r) }
        return PKEraserTool(.vector)
    }
}

// MARK: - geometria do traço

/// A borda que cada tinta acrescenta em volta do ponto (x, y), além da metade do tamanho.
internal func _pkBorda(_ t: PKInkingTool.InkType, _ tam: CGSize) -> (CGFloat, CGFloat) {
    let m = Swift.max(tam.width, tam.height) / 2
    switch t {
    case .marker: return (m + 2, tam.height / 2)
    case .pencil, .crayon, .watercolor: return (m + 2, m + 2)
    default: return (m + 1, m + 1)
    }
}

internal func _pkLimitesDoTraco(_ s: PKStroke) -> CGRect {
    let c = s.path
    let n = c._pontos.count
    guard n > 0 else { return .null }
    var minX = CGFloat.infinity, minY = CGFloat.infinity, maxX = -CGFloat.infinity, maxY = -CGFloat.infinity
    var tamMax = CGSize.zero
    let passos = Swift.max(1, (n - 1) * 8)
    for k in 0...passos {
        let t = n == 1 ? 0 : CGFloat(k) * CGFloat(n - 1) / CGFloat(passos)
        let p = c.interpolatedLocation(at: t).applying(s.transform)
        minX = Swift.min(minX, p.x); maxX = Swift.max(maxX, p.x)
        minY = Swift.min(minY, p.y); maxY = Swift.max(maxY, p.y)
    }
    for p in c._pontos {
        tamMax.width = Swift.max(tamMax.width, p.size.width)
        tamMax.height = Swift.max(tamMax.height, p.size.height)
    }
    // o tamanho do ponto também passa pelo transform (escala 2 dobra a largura do traço)
    let escala = (Swift.abs(s.transform.a * s.transform.d - s.transform.b * s.transform.c)).squareRoot()
    let tam = CGSize(width: tamMax.width * escala, height: tamMax.height * escala)
    let (bx, by) = _pkBorda(s.ink.inkType, tam)
    var r = CGRect(x: minX - bx, y: minY - by, width: maxX - minX + 2 * bx, height: maxY - minY + 2 * by)
    if let m = s.mask {
        let caixa = m.cgPath.boundingBoxOfPath.applying(s.transform)
        r = r.intersection(caixa)
    }
    return r
}

internal func _pkFaixasMascaradas(_ s: PKStroke) -> [ClosedRange<CGFloat>] {
    let n = s.path._pontos.count
    guard n > 0 else { return [] }
    let fim = CGFloat(n - 1)
    guard let m = s.mask else { return [0...fim] }
    let cg = m.cgPath
    let dentro: (CGFloat) -> Bool = { t in CGPathContainsPoint(cg, nil, s.path.interpolatedLocation(at: t), false) }
    if n == 1 { return dentro(0) ? [0...0] : [] }
    // amostra o parâmetro em passos de 1/64 e refina cada borda por bissecção
    var faixas: [ClosedRange<CGFloat>] = []
    let passo: CGFloat = 1.0 / 64
    var t: CGFloat = 0
    var antes = dentro(0)
    var ini: CGFloat? = antes ? 0 : nil
    while t < fim {
        let prox = Swift.min(t + passo, fim)
        let agora = dentro(prox)
        if agora != antes {
            let borda = _pkBusca(t, prox) { dentro($0) == agora }
            if agora { ini = borda } else if let i = ini { faixas.append(i...borda); ini = nil }
            antes = agora
        }
        t = prox
    }
    if let i = ini { faixas.append(i...fim) }
    return faixas.map { r in
        // arredonda o ruído da bissecção, como os valores limpos do macOS (1.5...2.5)
        let a = (r.lowerBound * 4096).rounded() / 4096, b = (r.upperBound * 4096).rounded() / 4096
        return a...Swift.max(a, b)
    }
}
