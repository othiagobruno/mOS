// mOS — PencilKit em Swift, parte 2: o caminho do traço (PKStrokePath) e a interpolação.
// Como no PencilKit do macOS, os pontos do caminho são os pontos de controle de uma B-spline cúbica uniforme, e o
// parâmetro vai de 0 (o primeiro ponto) a count - 1 (o último). A curva passa pelas pontas: antes do primeiro ponto e
// depois do último entra um ponto fantasma refletido (2·P0 − P1), o mesmo que o macOS faz (interpolatedLocation(at: 0)
// é o primeiro ponto e, num parâmetro inteiro k do meio, (P[k−1] + 4·P[k] + P[k+1]) / 6). Todas as grandezas do ponto
// (posição, tempo, tamanho, opacidade, força, ângulos...) são interpoladas pela mesma base.
import Foundation
import CoreGraphics

public struct PKStrokePath: RandomAccessCollection, Sendable {
    public typealias Element = PKStrokePoint
    public typealias Index = Int
    public typealias Indices = Range<PKStrokePath.Index>
    public typealias Iterator = IndexingIterator<PKStrokePath>
    public typealias SubSequence = Slice<PKStrokePath>

    internal var _pontos: [PKStrokePoint]
    internal var _data: Date
    internal var _id: UUID

    public init() {
        self._pontos = []
        self._data = Date()
        self._id = UUID()
    }

    public init<T>(controlPoints: T, creationDate: Date) where T: Sequence, T.Element == PKStrokePoint {
        self._pontos = Array(controlPoints)
        self._data = creationDate
        self._id = UUID()
    }

    /// Converte um caminho Bézier em pontos de controle: cada segmento reto entra com as duas pontas dobradas (a
    /// B-spline passa por elas e segue reta entre elas) e cada curva com amostras sobre ela; quem chama dá a pressão,
    /// o tamanho e o resto de cada ponto pelo pointProvider.
    public init(bezierPath: CGPath, creationDate: Date, pointProvider: (_ convertedPoint: PKStrokePath.ConvertedBezierPoint) -> PKStrokePoint) {
        let locais = _pkPontosDeBezier(bezierPath)
        var pontos: [PKStrokePoint] = []
        pontos.reserveCapacity(locais.count)
        for (i, l) in locais.enumerated() {
            let c = ConvertedBezierPoint(index: i, pointCount: locais.count, location: l.0, bezierSegmentIndex: l.1)
            pontos.append(pointProvider(c))
        }
        self._pontos = pontos
        self._data = creationDate
        self._id = UUID()
    }

    public struct ConvertedBezierPoint {
        public let index: Int
        public let pointCount: Int
        public let location: CGPoint
        public let bezierSegmentIndex: Int
    }

    public var creationDate: Date { _data }

    /// A mesma curva como Bézier cúbica: um moveto no início e um curveto por trecho entre parâmetros inteiros.
    public var bezierRepresentation: CGPath {
        let p = CGMutablePath()
        let n = _pontos.count
        guard n > 0 else { return p }
        p.move(to: interpolatedLocation(at: 0))
        if n == 1 { return p }
        for i in 0..<(n - 1) {
            let b0 = _pkLocal(_pontos, i - 1), b1 = _pkLocal(_pontos, i), b2 = _pkLocal(_pontos, i + 1), b3 = _pkLocal(_pontos, i + 2)
            let c1 = CGPoint(x: (4 * b1.x + 2 * b2.x) / 6, y: (4 * b1.y + 2 * b2.y) / 6)
            let c2 = CGPoint(x: (2 * b1.x + 4 * b2.x) / 6, y: (2 * b1.y + 4 * b2.y) / 6)
            let fim = CGPoint(x: (b1.x + 4 * b2.x + b3.x) / 6, y: (b1.y + 4 * b2.y + b3.y) / 6)
            _ = b0
            p.addCurve(to: fim, control1: c1, control2: c2)
        }
        return p
    }

    public func interpolatedLocation(at parametricValue: CGFloat) -> CGPoint {
        let (i, u) = _pkSegmento(parametricValue, _pontos.count)
        guard _pontos.count > 0 else { return .zero }
        let w = _pkPesos(u)
        let a = _pkLocal(_pontos, i - 1), b = _pkLocal(_pontos, i), c = _pkLocal(_pontos, i + 1), d = _pkLocal(_pontos, i + 2)
        return CGPoint(x: w.0 * a.x + w.1 * b.x + w.2 * c.x + w.3 * d.x, y: w.0 * a.y + w.1 * b.y + w.2 * c.y + w.3 * d.y)
    }

    public func interpolatedPoint(at parametricValue: CGFloat) -> PKStrokePoint {
        let n = _pontos.count
        guard n > 0 else {
            return PKStrokePoint(location: .zero, timeOffset: 0, size: .zero, opacity: 0, force: 0, azimuth: 0,
                                 altitude: 0, secondaryScale: 1, threshold: 0, lateralJitter: 0)
        }
        let (i, u) = _pkSegmento(parametricValue, n)
        let w = _pkPesos(u)
        func v(_ f: (PKStrokePoint) -> CGFloat) -> CGFloat {
            w.0 * _pkValor(_pontos, i - 1, f) + w.1 * _pkValor(_pontos, i, f) + w.2 * _pkValor(_pontos, i + 1, f) + w.3 * _pkValor(_pontos, i + 2, f)
        }
        return PKStrokePoint(location: interpolatedLocation(at: parametricValue), timeOffset: TimeInterval(v { CGFloat($0.timeOffset) }),
                             size: CGSize(width: v { $0.size.width }, height: v { $0.size.height }),
                             opacity: v { $0.opacity }, force: v { $0.force }, azimuth: v { $0.azimuth },
                             altitude: v { $0.altitude }, secondaryScale: v { $0._escala }, threshold: v { $0._limiar },
                             lateralJitter: v { $0._tremor })
    }

    public func interpolatedPoints(in range: ClosedRange<CGFloat>? = nil, by stride: PKStrokePath.InterpolatedSlice.Stride) -> PKStrokePath.InterpolatedSlice {
        let fim = CGFloat(Swift.max(_pontos.count - 1, 0))
        let r = range ?? (0...fim)
        let ini = Swift.min(Swift.max(r.lowerBound, 0), fim), ate = Swift.min(Swift.max(r.upperBound, 0), fim)
        return InterpolatedSlice(_caminho: self, _atual: ini, _fim: ate, _passo: stride, _acabou: _pontos.isEmpty)
    }

    /// O parâmetro que fica a uma distância (comprimento de arco), a um tempo ou a um passo do parâmetro dado.
    public func parametricValue(_ parametricValue: CGFloat, offsetBy step: PKStrokePath.InterpolatedSlice.Stride) -> CGFloat {
        let fim = CGFloat(Swift.max(_pontos.count - 1, 0))
        switch step {
        case .parametricStep(let s):
            return Swift.min(Swift.max(parametricValue + s, 0), fim)
        case .time(let dt):
            let alvo = interpolatedPoint(at: parametricValue).timeOffset + dt
            if dt >= 0 {
                if interpolatedPoint(at: fim).timeOffset <= alvo { return fim }
                return _pkBusca(parametricValue, fim) { self.interpolatedPoint(at: $0).timeOffset >= alvo }
            }
            if interpolatedPoint(at: 0).timeOffset >= alvo { return 0 }
            return _pkBusca(0, parametricValue) { self.interpolatedPoint(at: $0).timeOffset > alvo }
        case .distance(let d):
            if d == 0 { return parametricValue }
            let sentido: CGFloat = d > 0 ? 1 : -1
            var resta = Swift.abs(d)
            var t = parametricValue
            var p = interpolatedLocation(at: t)
            let dt: CGFloat = 1.0 / 64
            while resta > 0 {
                let prox = t + sentido * dt
                if prox <= 0 || prox >= fim {
                    let lim: CGFloat = sentido > 0 ? fim : 0
                    let q = interpolatedLocation(at: lim)
                    let l = _pkDist(p, q)
                    if l <= resta { return lim }
                    return t + sentido * (lim - t) * Swift.abs(resta / l)
                }
                let q = interpolatedLocation(at: prox)
                let l = _pkDist(p, q)
                if l >= resta { return t + sentido * dt * (l > 0 ? resta / l : 0) }
                resta -= l
                t = prox
                p = q
            }
            return t
        }
    }

    public struct InterpolatedSlice {
        public enum Stride {
            case distance(CGFloat)
            case time(TimeInterval)
            case parametricStep(CGFloat)
        }

        internal let _caminho: PKStrokePath
        internal var _atual: CGFloat
        internal let _fim: CGFloat
        internal let _passo: Stride
        internal var _acabou: Bool
    }

    public var startIndex: Int { 0 }
    public var endIndex: Int { _pontos.count }

    public subscript(index: PKStrokePath.Index) -> PKStrokePoint { _pontos[index] }

    /// O trecho do caminho entre dois parâmetros: os pontos de controle cujos índices caem na faixa, com as pontas
    /// interpoladas quando não são inteiras (o macOS devolve [P1, P2] para 1...2).
    public subscript(range: ClosedRange<CGFloat>) -> PKStrokePath {
        var r = PKStrokePath(controlPoints: _pkTrecho(self, range), creationDate: _data)
        r._id = UUID()
        return r
    }
}

extension PKStrokePath: Identifiable {
    public typealias ID = UUID

    public init<T>(controlPoints: T, creationDate: Date, id: UUID) where T: Sequence, T.Element == PKStrokePoint {
        self._pontos = Array(controlPoints)
        self._data = creationDate
        self._id = id
    }

    public var id: UUID { _id }
}

extension PKStrokePath.InterpolatedSlice: Sequence, IteratorProtocol {
    public typealias Element = PKStrokePoint
    public typealias Iterator = PKStrokePath.InterpolatedSlice

    /// O próximo ponto interpolado; o último é sempre o fim da faixa (o macOS devolve 0, 10, 20, 30 e o fim para um
    /// caminho de ~31,6 pontos de comprimento com passo de 10).
    public mutating func next() -> PKStrokePoint? {
        if _acabou { return nil }
        let p = _caminho.interpolatedPoint(at: _atual)
        if _atual >= _fim {
            _acabou = true
            return p
        }
        var prox = _caminho.parametricValue(_atual, offsetBy: _passo)
        if case .parametricStep(let s) = _passo, s <= 0 { prox = _fim }
        if case .distance(let d) = _passo, d <= 0 { prox = _fim }
        if case .time(let d) = _passo, d <= 0 { prox = _fim }
        if prox <= _atual { prox = _fim }
        _atual = Swift.min(prox, _fim)
        return p
    }
}

// MARK: - a matemática da B-spline

/// O ponto de controle i, com os fantasmas refletidos antes do primeiro e depois do último.
@inline(__always)
internal func _pkLocal(_ p: [PKStrokePoint], _ i: Int) -> CGPoint {
    let n = p.count
    if n == 0 { return .zero }
    if n == 1 { return p[0].location }
    if i < 0 {
        let a = p[0].location, b = p[1].location
        return CGPoint(x: 2 * a.x - b.x, y: 2 * a.y - b.y)
    }
    if i >= n {
        let a = p[n - 1].location, b = p[n - 2].location
        return CGPoint(x: 2 * a.x - b.x, y: 2 * a.y - b.y)
    }
    return p[i].location
}

@inline(__always)
internal func _pkValor(_ p: [PKStrokePoint], _ i: Int, _ f: (PKStrokePoint) -> CGFloat) -> CGFloat {
    let n = p.count
    if n == 0 { return 0 }
    if n == 1 { return f(p[0]) }
    if i < 0 { return 2 * f(p[0]) - f(p[1]) }
    if i >= n { return 2 * f(p[n - 1]) - f(p[n - 2]) }
    return f(p[i])
}

/// O trecho (índice do segmento, posição dentro dele) de um parâmetro, preso em 0...count−1.
@inline(__always)
internal func _pkSegmento(_ t: CGFloat, _ n: Int) -> (Int, CGFloat) {
    if n <= 1 { return (0, 0) }
    let fim = CGFloat(n - 1)
    let tt = t.isNaN ? 0 : Swift.min(Swift.max(t, 0), fim)
    var i = Int(tt.rounded(.down))
    if i >= n - 1 { i = n - 2 }
    return (i, tt - CGFloat(i))
}

/// Os pesos da B-spline cúbica uniforme nos pontos P[i−1], P[i], P[i+1], P[i+2] para u em [0, 1].
@inline(__always)
internal func _pkPesos(_ u: CGFloat) -> (CGFloat, CGFloat, CGFloat, CGFloat) {
    let u2 = u * u, u3 = u2 * u
    let w0 = (1 - u) * (1 - u) * (1 - u) / 6
    let w1 = (3 * u3 - 6 * u2 + 4) / 6
    let w2 = (-3 * u3 + 3 * u2 + 3 * u + 1) / 6
    let w3 = u3 / 6
    return (w0, w1, w2, w3)
}

@inline(__always)
internal func _pkDist(_ a: CGPoint, _ b: CGPoint) -> CGFloat {
    let dx = a.x - b.x, dy = a.y - b.y
    return (dx * dx + dy * dy).squareRoot()
}

/// Bissecção do menor parâmetro em [a, b] em que a condição (monótona) vale.
internal func _pkBusca(_ a: CGFloat, _ b: CGFloat, _ cond: (CGFloat) -> Bool) -> CGFloat {
    var lo = a, hi = b
    for _ in 0..<48 {
        let m = (lo + hi) / 2
        if cond(m) { hi = m } else { lo = m }
    }
    return hi
}

/// Os pontos de controle do trecho [r.lowerBound, r.upperBound] do caminho.
internal func _pkTrecho(_ c: PKStrokePath, _ r: ClosedRange<CGFloat>) -> [PKStrokePoint] {
    let n = c._pontos.count
    guard n > 0 else { return [] }
    let fim = CGFloat(n - 1)
    let a = Swift.min(Swift.max(r.lowerBound, 0), fim), b = Swift.min(Swift.max(r.upperBound, 0), fim)
    var out: [PKStrokePoint] = []
    if a != a.rounded() { out.append(c.interpolatedPoint(at: a)) }
    var k = Int(a.rounded(.up))
    while CGFloat(k) <= b && k < n { out.append(c._pontos[k]); k += 1 }
    if b != b.rounded() { out.append(c.interpolatedPoint(at: b)) }
    return out
}

/// As posições dos pontos de controle que reproduzem um CGPath (com o índice do segmento de desenho de cada uma).
internal func _pkPontosDeBezier(_ path: CGPath) -> [(CGPoint, Int)] {
    var out: [(CGPoint, Int)] = []
    var atual = CGPoint.zero, inicio = CGPoint.zero
    var seg = -1
    func reta(_ a: CGPoint, _ b: CGPoint) {
        seg += 1
        out.append((a, seg)); out.append((a, seg)); out.append((b, seg)); out.append((b, seg))
    }
    func curva(_ ponto: (CGFloat) -> CGPoint, _ amostras: Int) {
        seg += 1
        for k in 0...amostras { out.append((ponto(CGFloat(k) / CGFloat(amostras)), seg)) }
    }
    path.applyWithBlock { e in
        let el = e.pointee
        switch el.type {
        case .moveToPoint:
            atual = el.points[0]; inicio = atual
        case .addLineToPoint:
            let b = el.points[0]; reta(atual, b); atual = b
        case .addQuadCurveToPoint:
            let a = atual, c = el.points[0], b = el.points[1]
            curva({ t in
                let s = 1 - t
                return CGPoint(x: s * s * a.x + 2 * s * t * c.x + t * t * b.x, y: s * s * a.y + 2 * s * t * c.y + t * t * b.y)
            }, 4)
            atual = b
        case .addCurveToPoint:
            let a = atual, c1 = el.points[0], c2 = el.points[1], b = el.points[2]
            curva({ t in
                let s = 1 - t
                let x = s * s * s * a.x + 3 * s * s * t * c1.x + 3 * s * t * t * c2.x + t * t * t * b.x
                let y = s * s * s * a.y + 3 * s * s * t * c1.y + 3 * s * t * t * c2.y + t * t * t * b.y
                return CGPoint(x: x, y: y)
            }, 5)
            atual = b
        case .closeSubpath:
            if atual != inicio { reta(atual, inicio) }
            atual = inicio
        @unknown default:
            break
        }
    }
    return out
}
