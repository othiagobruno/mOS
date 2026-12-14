// mOS — overlay Swift do Vision: as observações (structs de valor sobre as VN*Observation do libSystem, vision*.c).
// Cada observação guarda os campos comuns em _VNComum e só tipos Codable/Hashable (os invólucros _VNFaixa, _VNBuffer,
// _VNMatriz* de VisionOnda6Basicos.swift), para o == e o Codable sintetizados; o hash(into:) é o da extensão de
// VisionObservation (pelo uuid), como no SDK.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia
import simd

// ---------------------------------------------------------------- campos comuns

internal struct _VNComum: Codable, Hashable, @unchecked Sendable {
    var uuid: UUID
    var confianca: Float
    var faixa: _VNFaixa?
    var descritor: RequestDescriptor?
    init(_ o: VNObservation, _ d: RequestDescriptor?) {
        uuid = _vnUUID(o.uuid); confianca = o.confidence; faixa = _vnFaixa(o.timeRange); descritor = d
    }
    init(confianca: Float = 1, descritor: RequestDescriptor?) {
        uuid = UUID(); self.confianca = confianca; faixa = nil; self.descritor = descritor
    }
}

@inline(__always) internal func _vnP(_ p: CGPoint) -> NormalizedPoint { NormalizedPoint(normalizedPoint: p) }
@inline(__always) internal func _vnR(_ r: CGRect) -> NormalizedRect { NormalizedRect(normalizedRect: r) }
@inline(__always) internal func _vnRad(_ v: Double) -> Measurement<UnitAngle> { Measurement(value: v, unit: UnitAngle.radians) }

// ---------------------------------------------------------------- contornos (ContoursObservation.Contour = NormalizedRegion)

/// a geometria de um contorno, em valor (o VNContour do libSystem é copiado na criação)
internal struct _VNContorno: Codable, Hashable, Sendable {
    var pontos: [SIMD2<Float>]
    var filhos: [_VNContorno]
    var indice: IndexPath
    var aspecto: Float
    init(pontos: [SIMD2<Float>], filhos: [_VNContorno] = [], indice: IndexPath = IndexPath(), aspecto: Float = 1) {
        self.pontos = pontos; self.filhos = filhos; self.indice = indice; self.aspecto = aspecto
    }
    init(_ c: VNContour) {
        let n = c.pointCount
        let p: UnsafePointer<simd_float2>? = c.__normalizedPoints
        if let p = p, n > 0 { pontos = Array(UnsafeBufferPointer(start: p, count: n)) } else { pontos = [] }
        filhos = _vnArray(c.childContours, as: VNContour.self).map { _VNContorno($0) }
        indice = IndexPath._unconditionallyBridgeFromObjectiveC(c.indexPath)
        aspecto = c.aspectRatio
    }
    /// contorno fechado de um quadrilátero (região de um código de barras ou de uma linha de texto)
    init(quad: [NormalizedPoint]) {
        let pts = quad.map { SIMD2<Float>(Float(_vnD($0.x)), Float(_vnD($0.y))) }
        let caixa = _vnCaixa(quad)
        let h = _vnD(caixa.height)
        self.init(pontos: pts, aspecto: h > 0 ? Float(_vnD(caixa.width) / h) : 1)
    }
}

extension ContoursObservation {
    public struct Contour : @unchecked Sendable, Equatable, Hashable, CustomStringConvertible {
        internal let _c: _VNContorno
        internal init(_c: _VNContorno) { self._c = _c }

        public var aspectRatio: Float { _c.aspecto }
        public var indexPath: IndexPath { _c.indice }
        public var normalizedPath: CGPath {
            let p = CGMutablePath()
            _vnTracar(p, _c.pontos)
            return p
        }
        public var pointCount: Int { _c.pontos.count }
        public var normalizedPoints: [simd_float2] { _c.pontos }
        public var childContours: [ContoursObservation.Contour] { _c.filhos.map { Contour(_c: $0) } }
        public var description: String { "Contour(indexPath: \(indexPath), pointCount: \(pointCount), childContours: \(_c.filhos.count))" }

        /// área pela fórmula do laço (shoelace); com useOrientedArea, o sinal dá o sentido (positivo = anti-horário)
        public func calculateArea(useOrientedArea: Bool = false) -> Double {
            let p = _c.pontos
            guard p.count > 2 else { return 0 }
            var s = 0.0
            for i in 0..<p.count {
                let a = p[i], b = p[(i + 1) % p.count]
                s += Double(a.x) * Double(b.y) - Double(b.x) * Double(a.y)
            }
            return useOrientedArea ? s / 2 : abs(s) / 2
        }
        public func calculatePerimeter() -> Double {
            let p = _c.pontos
            guard p.count > 1 else { return 0 }
            var s = 0.0
            for i in 0..<p.count {
                let a = p[i], b = p[(i + 1) % p.count]
                let dx = Double(b.x - a.x), dy = Double(b.y - a.y)
                s += (dx * dx + dy * dy).squareRoot()
            }
            return s
        }
        public func boundingCircle() -> NormalizedCircle { NormalizedCircle.boundingCircle(for: points) }
        /// simplificação de Douglas-Peucker com a tolerância epsilon (em coordenadas normalizadas)
        public func polygonApproximation(epsilon: Float) throws -> ContoursObservation.Contour {
            guard epsilon >= 0 else { throw VisionError.invalidArgument("epsilon não pode ser negativo.") }
            var c = _c
            c.pontos = _vnDouglasPeucker(_c.pontos, Double(epsilon))
            c.filhos = []
            return Contour(_c: c)
        }
    }
}
extension ContoursObservation.Contour {
    public var points: [NormalizedPoint] { _c.pontos.map { NormalizedPoint(x: CGFloat(Double($0.x)), y: CGFloat(Double($0.y))) } }
    /// o retângulo de menor área (girado) que contém o contorno
    public var boundingQuad: RectangleObservation {
        let q = _vnRetanguloMinimo(_c.pontos.map { (Double($0.x), Double($0.y)) })
        func n(_ p: (Double, Double)) -> NormalizedPoint { NormalizedPoint(x: CGFloat(p.0), y: CGFloat(p.1)) }
        return RectangleObservation(topLeft: n(q[0]), topRight: n(q[1]), bottomRight: n(q[2]), bottomLeft: n(q[3]))
    }
    public var boundingBox: NormalizedRect { _vnCaixa(points) }
}

internal func _vnTracar(_ p: CGMutablePath, _ pts: [SIMD2<Float>]) {
    guard let p0 = pts.first else { return }
    p.move(to: CGPoint(x: Double(p0.x), y: Double(p0.y)))
    for q in pts.dropFirst() { p.addLine(to: CGPoint(x: Double(q.x), y: Double(q.y))) }
    p.closeSubpath()
}

internal func _vnDouglasPeucker(_ p: [SIMD2<Float>], _ eps: Double) -> [SIMD2<Float>] {
    guard p.count > 2 else { return p }
    var manter = [Bool](repeating: false, count: p.count)
    manter[0] = true; manter[p.count - 1] = true
    var pilha: [(Int, Int)] = [(0, p.count - 1)]
    while let (i, j) = pilha.popLast() {
        guard j > i + 1 else { continue }
        let ax = Double(p[i].x), ay = Double(p[i].y), bx = Double(p[j].x), by = Double(p[j].y)
        let dx = bx - ax, dy = by - ay, l = (dx * dx + dy * dy).squareRoot()
        var maior = -1.0, k = i
        for m in (i + 1)..<j {
            let px = Double(p[m].x), py = Double(p[m].y)
            let d = l > 0 ? abs(dy * px - dx * py + bx * ay - by * ax) / l : ((px - ax) * (px - ax) + (py - ay) * (py - ay)).squareRoot()
            if d > maior { maior = d; k = m }
        }
        if maior > eps { manter[k] = true; pilha.append((i, k)); pilha.append((k, j)) }
    }
    var r: [SIMD2<Float>] = []
    for (i, q) in p.enumerated() where manter[i] { r.append(q) }
    return r
}

/// retângulo de menor área (girado) pela envoltória convexa: cantos na ordem topLeft, topRight, bottomRight, bottomLeft
internal func _vnRetanguloMinimo(_ pts: [(Double, Double)]) -> [(Double, Double)] {
    guard !pts.isEmpty else { return [(0, 0), (0, 0), (0, 0), (0, 0)] }
    // envoltória pela cadeia monótona de Andrew
    let s = pts.sorted { $0.0 < $1.0 || ($0.0 == $1.0 && $0.1 < $1.1) }
    func cruz(_ o: (Double, Double), _ a: (Double, Double), _ b: (Double, Double)) -> Double {
        (a.0 - o.0) * (b.1 - o.1) - (a.1 - o.1) * (b.0 - o.0)
    }
    var baixo: [(Double, Double)] = [], cima: [(Double, Double)] = []
    for p in s {
        while baixo.count >= 2 && cruz(baixo[baixo.count - 2], baixo[baixo.count - 1], p) <= 0 { baixo.removeLast() }
        baixo.append(p)
    }
    for p in s.reversed() {
        while cima.count >= 2 && cruz(cima[cima.count - 2], cima[cima.count - 1], p) <= 0 { cima.removeLast() }
        cima.append(p)
    }
    var h = Array(baixo.dropLast()) + Array(cima.dropLast())
    if h.isEmpty { h = [s[0]] }
    // para cada aresta da envoltória, a caixa alinhada a ela
    var melhor: [(Double, Double)] = []
    var menorArea = Double.infinity
    let n = h.count
    for i in 0..<max(n, 1) {
        let a = h[i], b = h[(i + 1) % n]
        var ux = b.0 - a.0, uy = b.1 - a.1
        let l = (ux * ux + uy * uy).squareRoot()
        if l > 0 { ux /= l; uy /= l } else { ux = 1; uy = 0 }
        var mnU = Double.infinity, mxU = -Double.infinity, mnV = Double.infinity, mxV = -Double.infinity
        for p in h {
            let u = p.0 * ux + p.1 * uy, v = -p.0 * uy + p.1 * ux
            mnU = min(mnU, u); mxU = max(mxU, u); mnV = min(mnV, v); mxV = max(mxV, v)
        }
        let area = (mxU - mnU) * (mxV - mnV)
        if area < menorArea {
            menorArea = area
            func volta(_ u: Double, _ v: Double) -> (Double, Double) { (u * ux - v * uy, u * uy + v * ux) }
            melhor = [volta(mnU, mnV), volta(mxU, mnV), volta(mxU, mxV), volta(mnU, mxV)]
        }
    }
    // ordena: os dois de cima (maior y) e os dois de baixo, cada par da esquerda para a direita
    let porY = melhor.sorted { $0.1 > $1.1 }
    let topo = porY.prefix(2).sorted { $0.0 < $1.0 }, base = porY.suffix(2).sorted { $0.0 < $1.0 }
    return [topo[0], topo[1], base[1], base[0]]
}

public struct ContoursObservation : VisionObservation, @unchecked Sendable {
    internal var _c: _VNComum
    internal let _raiz: [_VNContorno]
    internal let _total: Int
    public var contourCount: Int { _total }
    public var normalizedPath: CGPath {
        let p = CGMutablePath()
        func todos(_ c: _VNContorno) { _vnTracar(p, c.pontos); for f in c.filhos { todos(f) } }
        for c in _raiz { todos(c) }
        return p
    }
    public var topLevelContours: [ContoursObservation.Contour] { _raiz.map { Contour(_c: $0) } }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "ContoursObservation(uuid: \(uuid), contourCount: \(contourCount), topLevelContours: \(_raiz.count))" }
    /// o contorno de índice `index` na ordem em largura (os de primeiro nível, depois os filhos), como no VNContoursObservation
    public func contourAtIndex(_ index: Int) -> ContoursObservation.Contour? {
        guard index >= 0 else { return nil }
        var fila = _raiz, i = 0
        while i < fila.count {
            if i == index { return Contour(_c: fila[i]) }
            fila.append(contentsOf: fila[i].filhos)
            i += 1
        }
        return nil
    }
    public func countourAtIndexPath(_ indexPath: IndexPath) -> ContoursObservation.Contour? {
        var nivel = _raiz
        var atual: _VNContorno? = nil
        for i in indexPath {
            guard i >= 0, i < nivel.count else { return nil }
            atual = nivel[i]
            nivel = nivel[i].filhos
        }
        return atual.map { Contour(_c: $0) }
    }
    internal init(_ o: VNContoursObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        _raiz = _vnArray(o.topLevelContours, as: VNContour.self).map { _VNContorno($0) }
        _total = o.contourCount
    }
}
extension ContoursObservation {
    public init(_ observation: VNContoursObservation) {
        self.init(observation, descritor: .detectContoursRequest(.revision1))
    }
}

// ---------------------------------------------------------------- retângulos e objetos

public struct RectangleObservation : VisionObservation, QuadrilateralProviding {
    internal var _c: _VNComum
    public let topLeft: NormalizedPoint
    public let topRight: NormalizedPoint
    public let bottomRight: NormalizedPoint
    public let bottomLeft: NormalizedPoint
    public init(topLeft: NormalizedPoint, topRight: NormalizedPoint, bottomRight: NormalizedPoint, bottomLeft: NormalizedPoint) {
        _c = _VNComum(descritor: nil)
        self.topLeft = topLeft; self.topRight = topRight; self.bottomRight = bottomRight; self.bottomLeft = bottomLeft
    }
    internal init(_ o: VNRectangleObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        topLeft = _vnP(o.topLeft); topRight = _vnP(o.topRight); bottomRight = _vnP(o.bottomRight); bottomLeft = _vnP(o.bottomLeft)
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "RectangleObservation(uuid: \(uuid), confidence: \(confidence), topLeft: \(topLeft), topRight: \(topRight), bottomRight: \(bottomRight), bottomLeft: \(bottomLeft))"
    }
    /// o VNRectangleObservation equivalente (entrada dos pedidos de rastreamento do libSystem)
    internal var _vn: VNRectangleObservation {
        VNRectangleObservation(requestRevision: 1, topLeft: topLeft.cgPoint, bottomLeft: bottomLeft.cgPoint,
                               bottomRight: bottomRight.cgPoint, topRight: topRight.cgPoint)
    }
}
extension RectangleObservation {
    public init(_ observation: VNRectangleObservation) {
        self.init(observation, descritor: .detectRectanglesRequest(.revision1))
    }
}

public struct DetectedObjectObservation : VisionObservation, BoundingBoxProviding {
    internal var _c: _VNComum
    public init(boundingBox: NormalizedRect) {
        _c = _VNComum(descritor: nil)
        self.boundingBox = boundingBox
    }
    internal init(_ o: VNDetectedObjectObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        boundingBox = _vnR(o.boundingBox)
    }
    public var boundingBox: NormalizedRect
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "DetectedObjectObservation(uuid: \(uuid), confidence: \(confidence), boundingBox: \(boundingBox))" }
}
extension DetectedObjectObservation {
    public init(_ observation: VNDetectedObjectObservation) {
        self.init(observation, descritor: .trackObjectRequest(.revision2))
    }
}

public struct HumanObservation : VisionObservation, BoundingBoxProviding {
    internal var _c: _VNComum
    public let isUpperBodyOnly: Bool
    public let boundingBox: NormalizedRect
    internal init(_ o: VNHumanObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        isUpperBodyOnly = o.upperBodyOnly
        boundingBox = _vnR(o.boundingBox)
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "HumanObservation(uuid: \(uuid), confidence: \(confidence), boundingBox: \(boundingBox), isUpperBodyOnly: \(isUpperBodyOnly))"
    }
}
extension HumanObservation {
    public init(boundingBox: NormalizedRect, revision: DetectHumanRectanglesRequest.Revision? = nil) {
        _c = _VNComum(descritor: .detectHumanRectanglesRequest(revision ?? .revision2))
        isUpperBodyOnly = false
        self.boundingBox = boundingBox
    }
}
extension HumanObservation {
    public init(_ observation: VNHumanObservation) {
        self.init(observation, descritor: .detectHumanRectanglesRequest(.revision2))
    }
}

// ---------------------------------------------------------------- rostos

public struct FaceObservation : VisionObservation, BoundingBoxProviding {
    internal var _c: _VNComum
    public init(boundingBox: NormalizedRect, revision: DetectFaceRectanglesRequest.Revision? = nil) {
        _c = _VNComum(descritor: .detectFaceRectanglesRequest(revision ?? .revision3))
        landmarks = nil
        roll = _vnRad(0); yaw = _vnRad(0); pitch = _vnRad(0)
        captureQuality = nil
        self.boundingBox = boundingBox
    }
    internal init(_ o: VNFaceObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        let caixa = _vnR(o.boundingBox)
        boundingBox = caixa
        roll = _vnRad(o.roll?.doubleValue ?? 0)
        yaw = _vnRad(o.yaw?.doubleValue ?? 0)
        pitch = _vnRad(o.pitch?.doubleValue ?? 0)
        landmarks = o.landmarks.map { Landmarks2D($0, rosto: caixa, descritor: descritor) }
        captureQuality = o.__faceCaptureQuality.map { CaptureQuality(score: $0.floatValue, originatingRequestDescriptor: descritor) }
    }
    public var landmarks: FaceObservation.Landmarks2D?
    public let roll: Measurement<UnitAngle>
    public let yaw: Measurement<UnitAngle>
    public let pitch: Measurement<UnitAngle>
    public var captureQuality: FaceObservation.CaptureQuality?
    public var boundingBox: NormalizedRect
    public var faceCaptureQuality: Float? { captureQuality?.score }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "FaceObservation(uuid: \(uuid), confidence: \(confidence), boundingBox: \(boundingBox), roll: \(roll), yaw: \(yaw), pitch: \(pitch), landmarks: \(landmarks.map { $0.description } ?? "nil"), captureQuality: \(captureQuality.map { $0.description } ?? "nil"))"
    }
}
extension FaceObservation {
    public struct CaptureQuality : Sendable, Hashable, Equatable, Codable, CustomStringConvertible {
        public let score: Float
        public let originatingRequestDescriptor: RequestDescriptor?
        internal init(score: Float, originatingRequestDescriptor: RequestDescriptor?) {
            self.score = score; self.originatingRequestDescriptor = originatingRequestDescriptor
        }
        public var description: String { "CaptureQuality(score: \(score))" }
    }
}
extension FaceObservation {
    public struct Landmarks2D : Codable, Equatable, Sendable, CustomStringConvertible, Hashable {
        public let allPoints: FaceObservation.Landmarks2D.Region
        public let faceContour: FaceObservation.Landmarks2D.Region
        public let leftEye: FaceObservation.Landmarks2D.Region
        public let rightEye: FaceObservation.Landmarks2D.Region
        public let leftEyebrow: FaceObservation.Landmarks2D.Region
        public let rightEyebrow: FaceObservation.Landmarks2D.Region
        public let nose: FaceObservation.Landmarks2D.Region
        public let noseCrest: FaceObservation.Landmarks2D.Region
        public let medianLine: FaceObservation.Landmarks2D.Region
        public let outerLips: FaceObservation.Landmarks2D.Region
        public let innerLips: FaceObservation.Landmarks2D.Region
        public let leftPupil: FaceObservation.Landmarks2D.Region
        public let rightPupil: FaceObservation.Landmarks2D.Region
        public let originatingRequestDescriptor: RequestDescriptor?
        public var description: String { "Landmarks2D(allPoints: \(allPoints.points.count) pontos)" }
        internal init(_ l: VNFaceLandmarks2D, rosto: NormalizedRect, descritor: RequestDescriptor?) {
            func r(_ x: VNFaceLandmarkRegion2D?) -> Region { Region(x, rosto: rosto, descritor: descritor) }
            allPoints = r(l.allPoints); faceContour = r(l.faceContour)
            leftEye = r(l.leftEye); rightEye = r(l.rightEye)
            leftEyebrow = r(l.leftEyebrow); rightEyebrow = r(l.rightEyebrow)
            nose = r(l.nose); noseCrest = r(l.noseCrest); medianLine = r(l.medianLine)
            outerLips = r(l.outerLips); innerLips = r(l.innerLips)
            leftPupil = r(l.leftPupil); rightPupil = r(l.rightPupil)
            originatingRequestDescriptor = descritor
        }
    }
}
extension FaceObservation.Landmarks2D {
    public struct Region : Codable, Equatable, Sendable, Hashable, CustomStringConvertible {
        public enum PointsClassification : Codable, Hashable, Sendable, Equatable {
            case closedPath
            case disconnected
            case openPath
        }
        public let pointsClassification: FaceObservation.Landmarks2D.Region.PointsClassification
        /// os pontos, normalizados na imagem inteira (o VNFaceLandmarkRegion2D os dá relativos à caixa do rosto)
        public let points: [NormalizedPoint]
        public let precisionEstimatesPerPoint: [Float]?
        public let originatingRequestDescriptor: RequestDescriptor?
        public func pointsInImageCoordinates(_ imageSize: CGSize, origin: CoordinateOrigin = .lowerLeft) -> [CGPoint] {
            points.map { $0.toImageCoordinates(imageSize, origin: origin) }
        }
        public var description: String { "Region(\(points.count) pontos, \(pointsClassification))" }
        internal init(_ r: VNFaceLandmarkRegion2D?, rosto: NormalizedRect, descritor: RequestDescriptor?) {
            originatingRequestDescriptor = descritor
            guard let r = r else { pointsClassification = .disconnected; points = []; precisionEstimatesPerPoint = nil; return }
            switch r.pointsClassification {      // VNPointsClassification: 0 desconexo, 1 aberto, 2 fechado
            case 1: pointsClassification = .openPath
            case 2: pointsClassification = .closedPath
            default: pointsClassification = .disconnected
            }
            let n = Int(r.pointCount)
            let base: UnsafePointer<CGPoint>? = r.__normalizedPoints
            var pts: [NormalizedPoint] = []
            if let base = base, n > 0 {
                let ox = _vnD(rosto.origin.x), oy = _vnD(rosto.origin.y), w = _vnD(rosto.width), h = _vnD(rosto.height)
                for i in 0..<n {
                    pts.append(NormalizedPoint(x: CGFloat(ox + _vnD(base[i].x) * w), y: CGFloat(oy + _vnD(base[i].y) * h)))
                }
            }
            points = pts
            let est = r.__precisionEstimatesPerPoint
            precisionEstimatesPerPoint = est.map { _vnArray($0, as: NSNumber.self).map { $0.floatValue } }
        }
    }
}
extension FaceObservation {
    public init(_ observation: VNFaceObservation) {
        self.init(observation, descritor: .detectFaceRectanglesRequest(.revision3))
    }
}

// ---------------------------------------------------------------- classificação e objetos reconhecidos

public struct ClassificationObservation : VisionObservation, @unchecked Sendable {
    internal var _c: _VNComum
    public let identifier: String
    internal let _temCurva: Bool
    public var hasPrecisionRecallCurve: Bool { _temCurva }
    internal init(_ o: VNClassificationObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        identifier = _vnStr(o.identifier)
        _temCurva = o.hasPrecisionRecallCurve
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "ClassificationObservation(identifier: \(identifier), confidence: \(confidence))" }
    /// sem a curva de precisão/revocação do modelo (o mOS não tem os classificadores), a resposta é false, como no
    /// VNClassificationObservation sem curva
    public func hasMinimumRecall(_ minimumRecall: Float, forPrecision precision: Float) -> Bool {
        _temCurva && minimumRecall <= confidence && precision <= confidence
    }
    public func hasMinimumPrecision(_ minimumPrecision: Float, forRecall recall: Float) -> Bool {
        _temCurva && minimumPrecision <= confidence && recall <= confidence
    }
}
extension ClassificationObservation {
    public init(_ observation: VNClassificationObservation) {
        self.init(observation, descritor: .classifyImageRequest(.revision2))
    }
}

public struct RecognizedObjectObservation : VisionObservation, BoundingBoxProviding {
    internal var _c: _VNComum
    public let labels: [ClassificationObservation]
    public let boundingBox: NormalizedRect
    internal init(_ o: VNRecognizedObjectObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        labels = _vnArray(o.labels, as: VNClassificationObservation.self).map { ClassificationObservation($0, descritor: descritor) }
        boundingBox = _vnR(o.boundingBox)
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "RecognizedObjectObservation(uuid: \(uuid), confidence: \(confidence), boundingBox: \(boundingBox), labels: \(labels.map { $0.identifier }))"
    }
}
extension RecognizedObjectObservation {
    public init(_ observation: VNRecognizedObjectObservation) {
        self.init(observation, descritor: .recognizeAnimalsRequest(.revision2))
    }
}

// ---------------------------------------------------------------- códigos de barras

public struct BarcodeObservation : VisionObservation, QuadrilateralProviding {
    public enum CompositeType : Codable, Equatable, Hashable, Sendable {
        case gs1TypeA
        case gs1TypeB
        case gs1TypeC
        case linked
    }
    internal var _c: _VNComum
    public let payloadString: String?
    public let payloadData: Data?
    /// o leitor do libSystem não separa a parte composta (GS1) nem detecta inversão de cores
    public let supplementalPayloadString: String?
    public let supplementalPayloadData: Data?
    public let supplementalCompositeType: BarcodeObservation.CompositeType?
    public let isGS1DataCarrier: Bool
    public let symbology: BarcodeSymbology
    public let isColorInverted: Bool
    public let topLeft: NormalizedPoint
    public let topRight: NormalizedPoint
    public let bottomRight: NormalizedPoint
    public let bottomLeft: NormalizedPoint
    public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _VNContorno(quad: [topLeft, topRight, bottomRight, bottomLeft])) }
    internal init(_ o: VNBarcodeObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        payloadString = o.payloadStringValue.map { _vnStr($0) }
        payloadData = o.payloadData.map { Data._unconditionallyBridgeFromObjectiveC($0) }
        supplementalPayloadString = nil
        supplementalPayloadData = nil
        supplementalCompositeType = nil
        let s = BarcodeSymbology(_vnNome: _vnStr(o.symbology.rawValue)) ?? .qr
        symbology = s
        isGS1DataCarrier = s == .gs1DataBar || s == .gs1DataBarExpanded || s == .gs1DataBarLimited
        isColorInverted = false
        topLeft = _vnP(o.topLeft); topRight = _vnP(o.topRight); bottomRight = _vnP(o.bottomRight); bottomLeft = _vnP(o.bottomLeft)
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "BarcodeObservation(symbology: \(symbology), payloadString: \(payloadString ?? "nil"), confidence: \(confidence), boundingBox: \(boundingBox))"
    }
}
extension BarcodeObservation {
    public init(_ observation: VNBarcodeObservation) {
        self.init(observation, descritor: .detectBarcodesRequest(.revision4))
    }
}

// ---------------------------------------------------------------- texto

public struct TextObservation : VisionObservation, QuadrilateralProviding {
    internal var _c: _VNComum
    public let characterBoxes: [RectangleObservation]?
    public let boundingBox: NormalizedRect
    public let topLeft: NormalizedPoint
    public let topRight: NormalizedPoint
    public let bottomRight: NormalizedPoint
    public let bottomLeft: NormalizedPoint
    internal init(_ o: VNRectangleObservation, caracteres: [RectangleObservation]?, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        characterBoxes = caracteres
        boundingBox = _vnR(o.boundingBox)
        topLeft = _vnP(o.topLeft); topRight = _vnP(o.topRight); bottomRight = _vnP(o.bottomRight); bottomLeft = _vnP(o.bottomLeft)
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "TextObservation(uuid: \(uuid), confidence: \(confidence), boundingBox: \(boundingBox), characterBoxes: \(characterBoxes?.count ?? 0))"
    }
}

public struct RecognizedText : Equatable, Hashable, @unchecked Sendable, CustomStringConvertible {
    internal let _texto: String
    internal let _confianca: Float
    /// o quadrilátero da linha (topLeft, topRight, bottomRight, bottomLeft), para a caixa de um trecho
    internal let _quad: [NormalizedPoint]
    internal init(_ t: VNRecognizedText, quad: [NormalizedPoint]) {
        _texto = _vnStr(t.string); _confianca = t.confidence; _quad = quad
    }
    public var string: String { _texto }
    public var confidence: Float { _confianca }
    public var description: String { "RecognizedText(string: \(string), confidence: \(confidence))" }
    /// a caixa do trecho, pela fração dos caracteres ao longo da linha (como o boundingBoxForRange: do libSystem)
    public func boundingBox(for range: Range<String.Index>) -> RectangleObservation? {
        guard _quad.count == 4, range.lowerBound >= _texto.startIndex, range.upperBound <= _texto.endIndex else { return nil }
        let n = _texto.count
        guard n > 0 else { return nil }
        let a = Double(_texto.distance(from: _texto.startIndex, to: range.lowerBound)) / Double(n)
        let b = Double(_texto.distance(from: _texto.startIndex, to: range.upperBound)) / Double(n)
        func mistura(_ p: NormalizedPoint, _ q: NormalizedPoint, _ t: Double) -> NormalizedPoint {
            NormalizedPoint(x: CGFloat(_vnD(p.x) + (_vnD(q.x) - _vnD(p.x)) * t), y: CGFloat(_vnD(p.y) + (_vnD(q.y) - _vnD(p.y)) * t))
        }
        let tl = _quad[0], tr = _quad[1], br = _quad[2], bl = _quad[3]
        var r = RectangleObservation(topLeft: mistura(tl, tr, a), topRight: mistura(tl, tr, b),
                                     bottomRight: mistura(bl, br, b), bottomLeft: mistura(bl, br, a))
        r._c.confianca = _confianca
        r._c.descritor = .recognizeTextRequest(.revision3)
        return r
    }
}
extension RecognizedText : Codable {
}

public struct RecognizedTextObservation : VisionObservation, QuadrilateralProviding {
    public enum Direction : Sendable, Equatable, Hashable, Codable {
        case leftToRight
        case rightToLeft
        case topToBottom
    }
    internal var _c: _VNComum
    internal let _candidatos: [RecognizedText]
    public var transcript: String { _candidatos.first?.string ?? "" }
    public let recognitionLanguages: [Locale.Language]
    public let isTitle: Bool
    public let shouldWrapToNextLine: Bool?
    public let textDirection: RecognizedTextObservation.Direction?
    public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _VNContorno(quad: [topLeft, topRight, bottomRight, bottomLeft])) }
    public let topLeft: NormalizedPoint
    public let topRight: NormalizedPoint
    public let bottomRight: NormalizedPoint
    public let bottomLeft: NormalizedPoint
    internal init(_ o: VNRecognizedTextObservation, idiomas: [Locale.Language], maxCandidatos: Int, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        let q = [_vnP(o.topLeft), _vnP(o.topRight), _vnP(o.bottomRight), _vnP(o.bottomLeft)]
        topLeft = q[0]; topRight = q[1]; bottomRight = q[2]; bottomLeft = q[3]
        _candidatos = _vnArray(o.topCandidates(max(1, maxCandidatos)), as: VNRecognizedText.self).map { RecognizedText($0, quad: q) }
        recognitionLanguages = idiomas
        isTitle = false
        shouldWrapToNextLine = nil
        textDirection = .leftToRight
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "RecognizedTextObservation(transcript: \(transcript), confidence: \(confidence), boundingBox: \(boundingBox))"
    }
    public func topCandidates(_ maxCandidateCount: Int) -> [RecognizedText] { Array(_candidatos.prefix(max(0, maxCandidateCount))) }
}
extension RecognizedTextObservation {
    public init(_ observation: VNRecognizedTextObservation) {
        self.init(observation, idiomas: [], maxCandidatos: 10, descritor: .recognizeTextRequest(.revision3))
    }
}

// ---------------------------------------------------------------- impressão digital da imagem

public struct FeaturePrintObservation : VisionObservation {
    internal var _c: _VNComum
    public let data: Data
    public let elementCount: Int
    public let elementType: ElementType
    internal init(_ o: VNFeaturePrintObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        data = Data._unconditionallyBridgeFromObjectiveC(o.data)
        elementCount = Int(o.elementCount)
        elementType = o.elementType == 2 ? .double : .float           // VNElementType: 1 float, 2 double
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "FeaturePrintObservation(elementCount: \(elementCount), elementType: \(elementType))" }
    internal var _valores: [Double] {
        data.withUnsafeBytes { (raw: UnsafeRawBufferPointer) -> [Double] in
            switch elementType {
            case .float:
                let n = min(elementCount, raw.count / MemoryLayout<Float>.size)
                return (0..<n).map { Double(raw.loadUnaligned(fromByteOffset: $0 * MemoryLayout<Float>.size, as: Float.self)) }
            case .double:
                let n = min(elementCount, raw.count / MemoryLayout<Double>.size)
                return (0..<n).map { raw.loadUnaligned(fromByteOffset: $0 * MemoryLayout<Double>.size, as: Double.self) }
            }
        }
    }
    /// distância euclidiana entre os vetores, como o computeDistance:toFeaturePrintObservation:error:
    public func distance(to featurePrint: FeaturePrintObservation) throws -> Double {
        guard elementCount == featurePrint.elementCount, elementType == featurePrint.elementType else {
            throw VisionError.invalidArgument("As impressões digitais têm tipos ou tamanhos diferentes.")
        }
        let a = _valores, b = featurePrint._valores
        guard a.count == b.count else { throw VisionError.invalidArgument("As impressões digitais têm tamanhos diferentes.") }
        var s = 0.0
        for i in 0..<a.count { let d = a[i] - b[i]; s += d * d }
        return s.squareRoot()
    }
}
extension FeaturePrintObservation {
    public init(_ observation: VNFeaturePrintObservation) {
        self.init(observation, descritor: .generateImageFeaturePrintRequest(.revision2))
    }
}

// ---------------------------------------------------------------- horizonte e alinhamento

public struct HorizonObservation : VisionObservation {
    internal var _c: _VNComum
    public let transform: CGAffineTransform
    public let angle: Measurement<UnitAngle>
    internal init(_ o: VNHorizonObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        transform = o.transform
        angle = _vnRad(_vnD(o.angle))
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "HorizonObservation(angle: \(angle), confidence: \(confidence))" }
    /// a rotação que endireita o horizonte, em torno do centro de uma imagem desse tamanho
    public func transform(for imageSize: CGSize) -> CGAffineTransform {
        let t = angle.converted(to: UnitAngle.radians).value
        let c = cos(t), s = sin(t)
        let cx = _vnD(imageSize.width) / 2, cy = _vnD(imageSize.height) / 2
        // T(c) * R * T(-c)
        return CGAffineTransform(a: CGFloat(c), b: CGFloat(s), c: CGFloat(-s), d: CGFloat(c),
                                 tx: CGFloat(cx - c * cx + s * cy), ty: CGFloat(cy - s * cx - c * cy))
    }
}
extension HorizonObservation {
    public init(_ observation: VNHorizonObservation) {
        self.init(observation, descritor: .detectHorizonRequest(.revision1))
    }
}

public struct ImageTranslationAlignmentObservation : VisionObservation {
    internal var _c: _VNComum
    public let alignmentTransform: CGAffineTransform
    internal init(_ o: VNImageTranslationAlignmentObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        alignmentTransform = o.alignmentTransform
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "ImageTranslationAlignmentObservation(alignmentTransform: \(alignmentTransform))" }
    public init(_ observation: VNImageTranslationAlignmentObservation) {
        self.init(observation, descritor: .trackTranslationalImageRegistrationRequest(.revision1))
    }
}

public struct ImageHomographicAlignmentObservation : VisionObservation {
    internal var _c: _VNComum
    internal let _matriz: _VNMatriz3
    public var warpTransform: matrix_float3x3 { _matriz.m }
    internal init(_ o: VNImageHomographicAlignmentObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        _matriz = _VNMatriz3(o.warpTransform)
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "ImageHomographicAlignmentObservation(warpTransform: \(warpTransform))" }
}
extension ImageHomographicAlignmentObservation {
    public init(_ observation: VNImageHomographicAlignmentObservation) {
        self.init(observation, descritor: .trackHomographicImageRegistrationRequest(.revision1))
    }
}

// ---------------------------------------------------------------- estética, trajetórias, mancha da lente

public struct ImageAestheticsScoresObservation : VisionObservation {
    internal var _c: _VNComum
    public let isUtility: Bool
    public let overallScore: Float
    internal init(_ o: VNImageAestheticsScoresObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        isUtility = o.isUtility
        overallScore = o.overallScore
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String { "ImageAestheticsScoresObservation(overallScore: \(overallScore), isUtility: \(isUtility))" }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
}
extension ImageAestheticsScoresObservation {
    public init(_ observation: VNImageAestheticsScoresObservation) {
        self.init(observation, descritor: .calculateImageAestheticsScoresRequest(.revision1))
    }
}

public struct TrajectoryObservation : VisionObservation {
    internal var _c: _VNComum
    public let detectedPoints: [NormalizedPoint]
    public let projectedPoints: [NormalizedPoint]
    internal let _coef: [Float]
    public var equationCoefficients: simd_float3 { simd_float3(_coef[0], _coef[1], _coef[2]) }
    public let movingAverageRadius: CGFloat
    internal init(_ o: VNTrajectoryObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        detectedPoints = _vnArray(o.detectedPoints, as: VNPoint.self).map { _vnP($0.location) }
        projectedPoints = _vnArray(o.projectedPoints, as: VNPoint.self).map { _vnP($0.location) }
        let e = o.equationCoefficients
        _coef = [e.x, e.y, e.z]
        movingAverageRadius = o.movingAverageRadius
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "TrajectoryObservation(detectedPoints: \(detectedPoints.count), equationCoefficients: \(_coef), movingAverageRadius: \(_vnD(movingAverageRadius)))"
    }
}
extension TrajectoryObservation {
    public init(_ observation: VNTrajectoryObservation) {
        self.init(observation, descritor: .detectTrajectoriesRequest(.revision1))
    }
}

/// o libSystem não tem o detector de mancha de lente: a observação só existe decodificada ou vinda de outro sistema
public struct SmudgeObservation : VisionObservation {
    internal var _c: _VNComum
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "SmudgeObservation(confidence: \(confidence))" }
}

// ---------------------------------------------------------------- imagens (pixel buffers)

/// cria um CGImage de um CVPixelBuffer de um canal (float32 'L00f' ou 8 bits 'L008') ou BGRA de 32 bits
internal func _vnImagem(_ pb: CVPixelBuffer) throws -> CGImage {
    let w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb), bpr = CVPixelBufferGetBytesPerRow(pb)
    let f = CVPixelBufferGetPixelFormatType(pb)
    guard w > 0, h > 0 else { throw VisionError.invalidImage("O buffer de pixels está vazio.") }
    let cinzaF: OSType = 0x4C30_3066, cinza8: OSType = 0x4C30_3038, bgra: OSType = 0x4247_5241
    let canais: Int
    switch f {
    case cinzaF, cinza8: canais = 1
    case bgra: canais = 4
    default: throw VisionError.invalidFormat("Formato de pixel \(f) sem conversão para CGImage.")
    }
    let saidaBpr = w * canais
    let destino = UnsafeMutableRawPointer.allocate(byteCount: saidaBpr * h, alignment: 16)
    _ = CVPixelBufferLockBaseAddress(pb, 1)
    if let base = CVPixelBufferGetBaseAddress(pb) {
        for y in 0..<h {
            let src = base + y * bpr, dst = destino + y * saidaBpr
            if f == cinzaF {
                let fs = src.assumingMemoryBound(to: Float.self), ds = dst.assumingMemoryBound(to: UInt8.self)
                for x in 0..<w { ds[x] = UInt8(max(0, min(255, (fs[x] * 255).rounded()))) }
            } else {
                dst.copyMemory(from: src, byteCount: min(bpr, saidaBpr))
            }
        }
    } else {
        destino.initializeMemory(as: UInt8.self, repeating: 0, count: saidaBpr * h)
    }
    _ = CVPixelBufferUnlockBaseAddress(pb, 1)
    guard let prov = VNMOSCGDataProviderCreateWithData(nil, destino, saidaBpr * h, { _, dados, _ in
        UnsafeMutableRawPointer(mutating: dados).deallocate()
    }) else {
        destino.deallocate()
        throw VisionError.outOfMemory("Sem memória para a imagem.")
    }
    let espaco = canais == 1 ? VNMOSCGColorSpaceCreateDeviceGray() : VNMOSCGColorSpaceCreateDeviceRGB()
    // BGRA: alfa pré-multiplicado primeiro, ordem de 32 bits little-endian; cinza: sem alfa
    let info: UInt32 = canais == 1 ? 0 : (2 | (2 << 12))
    guard let img = VNMOSCGImageCreate(w, h, 8, 8 * canais, saidaBpr, espaco, info, prov, nil, false, 0) else {
        throw VisionError.operationFailed("CGImageCreate falhou.")
    }
    return img
}

public struct PixelBufferObservation : VisionObservation, @unchecked Sendable {
    internal var _c: _VNComum
    internal let _b: _VNBuffer
    internal let _nome: String?
    public var size: CGSize { CGSize(width: Double(CVPixelBufferGetWidth(_b.pb)), height: Double(CVPixelBufferGetHeight(_b.pb))) }
    public var pixelFormat: OSType { CVPixelBufferGetPixelFormatType(_b.pb) }
    public var cgImage: CGImage {
        get throws { try _vnImagem(_b.pb) }
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "PixelBufferObservation(size: \(size.formattedDescription), pixelFormat: \(pixelFormat), featureName: \(_nome ?? "nil"))"
    }
    public func withUnsafePointer<R>(_ body: (UnsafeRawPointer) -> R) -> R {
        _ = CVPixelBufferLockBaseAddress(_b.pb, 1)
        defer { _ = CVPixelBufferUnlockBaseAddress(_b.pb, 1) }
        if let base = CVPixelBufferGetBaseAddress(_b.pb) { return body(UnsafeRawPointer(base)) }
        var zero: UInt64 = 0
        return Swift.withUnsafePointer(to: &zero) { body(UnsafeRawPointer($0)) }
    }
    /// o valor do pixel (o primeiro canal; 8 bits viram 0...1)
    public func pixel(at point: NormalizedPoint) -> Float {
        let pb = _b.pb
        if pixelFormat == 0x4C30_3038 {
            let w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb)
            guard w > 0, h > 0 else { return 0 }
            let x = min(w - 1, max(0, Int(_vnD(point.x) * Double(w))))
            let y = min(h - 1, max(0, Int((1 - _vnD(point.y)) * Double(h))))
            _ = CVPixelBufferLockBaseAddress(pb, 1)
            defer { _ = CVPixelBufferUnlockBaseAddress(pb, 1) }
            guard let base = CVPixelBufferGetBaseAddress(pb) else { return 0 }
            return Float((base + y * CVPixelBufferGetBytesPerRow(pb)).assumingMemoryBound(to: UInt8.self)[x]) / 255
        }
        return _vnLerFloat(pb, point, canal: 0, canais: 1)
    }
    internal init(buffer: CVPixelBuffer, nome: String?, comum: _VNComum) {
        _c = comum; _b = _VNBuffer(buffer); _nome = nome
    }
    internal init(_ o: VNPixelBufferObservation, descritor: RequestDescriptor?) {
        self.init(buffer: o.pixelBuffer, nome: o.featureName.map { _vnStr($0) }, comum: _VNComum(o, descritor))
    }
}
extension PixelBufferObservation {
    public init?(_ observation: VNPixelBufferObservation) {
        self.init(observation, descritor: nil)
    }
}

public struct OpticalFlowObservation : VisionObservation, @unchecked Sendable {
    internal var _c: _VNComum
    internal let _b: _VNBuffer
    public var size: CGSize { CGSize(width: Double(CVPixelBufferGetWidth(_b.pb)), height: Double(CVPixelBufferGetHeight(_b.pb))) }
    public var pixelFormat: OSType { CVPixelBufferGetPixelFormatType(_b.pb) }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "OpticalFlowObservation(size: \(size.formattedDescription), pixelFormat: \(pixelFormat))" }
    public func withUnsafePointer<R>(_ body: (UnsafeRawPointer) -> R) -> R {
        _ = CVPixelBufferLockBaseAddress(_b.pb, 1)
        defer { _ = CVPixelBufferUnlockBaseAddress(_b.pb, 1) }
        if let base = CVPixelBufferGetBaseAddress(_b.pb) { return body(UnsafeRawPointer(base)) }
        var zero: UInt64 = 0
        return Swift.withUnsafePointer(to: &zero) { body(UnsafeRawPointer($0)) }
    }
    /// o deslocamento (dx, dy) em pixels no ponto, dos dois canais float32 ('2C0f') do fluxo
    public func flow(at point: NormalizedPoint) -> (Float, Float) {
        (_vnLerFloat(_b.pb, point, canal: 0, canais: 2), _vnLerFloat(_b.pb, point, canal: 1, canais: 2))
    }
    internal init(_ o: VNPixelBufferObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        _b = _VNBuffer(o.pixelBuffer)
    }
}
extension OpticalFlowObservation {
    /// só aceita o fluxo de dois canais float32 ('2C0f') que o VNTrackOpticalFlowRequest produz
    public init?(_ observation: VNPixelBufferObservation) {
        guard CVPixelBufferGetPixelFormatType(observation.pixelBuffer) == 0x3243_3066 else { return nil }
        self.init(observation, descritor: .trackOpticalFlowRequest(.revision1))
    }
}

public struct SaliencyImageObservation : VisionObservation {
    internal var _c: _VNComum
    public let salientObjects: [RectangleObservation]
    public let heatMap: PixelBufferObservation
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String { "SaliencyImageObservation(salientObjects: \(salientObjects.count), heatMap: \(heatMap.size.formattedDescription))" }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    internal init(_ o: VNSaliencyImageObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        salientObjects = _vnArray(o.salientObjects, as: VNRectangleObservation.self).map { RectangleObservation($0, descritor: descritor) }
        heatMap = PixelBufferObservation(o, descritor: descritor)
    }
}
extension SaliencyImageObservation {
    public init?(_ observation: VNSaliencyImageObservation) {
        self.init(observation, descritor: .generateAttentionBasedSaliencyImageRequest(.revision2))
    }
}

public struct InstanceMaskObservation : VisionObservation, @unchecked Sendable {
    internal var _c: _VNComum
    public let allInstances: IndexSet
    public let allInstancesMask: PixelBufferObservation
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String { "InstanceMaskObservation(allInstances: \(Array(allInstances)), mask: \(allInstancesMask.size.formattedDescription))" }
    public let originatingRequestDescriptor: RequestDescriptor?
    /// máscara float32 ('L00f') com 1 nos pixels das instâncias pedidas
    public func generateMask(for instances: IndexSet) throws -> CVPixelBuffer {
        let rotulos = allInstancesMask._b.pb
        let w = CVPixelBufferGetWidth(rotulos), h = CVPixelBufferGetHeight(rotulos)
        var out: CVPixelBuffer? = nil
        let st = CVPixelBufferCreate(nil, w, h, 0x4C30_3066, nil, &out)
        guard st == 0, let m = out else { throw VisionError.pixelBufferCreationFailed(st) }
        _ = CVPixelBufferLockBaseAddress(rotulos, 1); _ = CVPixelBufferLockBaseAddress(m, 0)
        defer { _ = CVPixelBufferUnlockBaseAddress(m, 0); _ = CVPixelBufferUnlockBaseAddress(rotulos, 1) }
        guard let src = CVPixelBufferGetBaseAddress(rotulos), let dst = CVPixelBufferGetBaseAddress(m) else {
            throw VisionError.invalidOperation("Máscara sem dados.")
        }
        let sbpr = CVPixelBufferGetBytesPerRow(rotulos), dbpr = CVPixelBufferGetBytesPerRow(m)
        let oito = CVPixelBufferGetPixelFormatType(rotulos) == 0x4C30_3038
        for y in 0..<h {
            let d = (dst + y * dbpr).assumingMemoryBound(to: Float.self)
            for x in 0..<w {
                let r: Int = oito ? Int((src + y * sbpr).assumingMemoryBound(to: UInt8.self)[x])
                                  : Int((src + y * sbpr).assumingMemoryBound(to: Float.self)[x])
                d[x] = r != 0 && instances.contains(r) ? 1 : 0
            }
        }
        return m
    }
    /// a máscara na resolução da imagem do handler (vizinho mais próximo)
    public func generateScaledMask(for instances: IndexSet, scaledToImageFrom requestHandler: ImageRequestHandler) throws -> CVPixelBuffer {
        let m = try generateMask(for: instances)
        let img = try _vnImagemDoHandler(requestHandler)
        return try _vnEscalar(m, larguraImagem: img.0, alturaImagem: img.1)
    }
    /// a imagem do handler (BGRA) com os pixels fora das instâncias zerados, opcionalmente recortada na caixa delas
    public func generateMaskedImage(for instances: IndexSet, imageFrom requestHandler: ImageRequestHandler, croppedToInstancesExtent: Bool = false) throws -> CVPixelBuffer {
        let m = try generateMask(for: instances)
        return try _vnMascarar(requestHandler, m, recortar: croppedToInstancesExtent)
    }
    /// as instâncias no ponto (vazio no fundo)
    public func instanceAtPoint(_ point: NormalizedPoint) -> IndexSet {
        let pb = allInstancesMask._b.pb
        let v: Float = CVPixelBufferGetPixelFormatType(pb) == 0x4C30_3038 ? allInstancesMask.pixel(at: point) * 255 : _vnLerFloat(pb, point, canal: 0, canais: 1)
        let i = Int(v.rounded())
        return i > 0 && allInstances.contains(i) ? IndexSet(integer: i) : IndexSet()
    }
    internal init(_ o: VNInstanceMaskObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        allInstances = IndexSet._unconditionallyBridgeFromObjectiveC(o.allInstances)
        allInstancesMask = PixelBufferObservation(buffer: o.instanceMask, nome: nil, comum: _VNComum(o, descritor))
        originatingRequestDescriptor = descritor
    }
}
extension InstanceMaskObservation {
    public init?(_ observation: VNInstanceMaskObservation) {
        self.init(observation, descritor: .generateForegroundInstanceMaskRequest(.revision1))
    }
}

/// as dimensões e os pixels BGRA da imagem de um ImageRequestHandler (CGImage, CVPixelBuffer BGRA ou arquivo)
internal func _vnImagemDoHandler(_ h: ImageRequestHandler) throws -> (Int, Int, CVPixelBuffer) {
    let alvo = try _vnImagemAlvo(h._alvo)
    switch alvo {
    case .pb(let pb):
        guard CVPixelBufferGetPixelFormatType(pb) == 0x4247_5241 else {
            throw VisionError.invalidFormat("A imagem do handler precisa ser BGRA de 32 bits.")
        }
        return (CVPixelBufferGetWidth(pb), CVPixelBufferGetHeight(pb), pb)
    case .cg(let img):
        let w = img.width, h = img.height
        var out: CVPixelBuffer? = nil
        let st = CVPixelBufferCreate(nil, w, h, 0x4247_5241, nil, &out)
        guard st == 0, let pb = out else { throw VisionError.pixelBufferCreationFailed(st) }
        _ = CVPixelBufferLockBaseAddress(pb, 0)
        defer { _ = CVPixelBufferUnlockBaseAddress(pb, 0) }
        guard let base = CVPixelBufferGetBaseAddress(pb),
              let ctx = VNMOSCGBitmapContextCreate(base, w, h, 8, CVPixelBufferGetBytesPerRow(pb),
                                                   VNMOSCGColorSpaceCreateDeviceRGB(), 2 | (2 << 12)) else {
            throw VisionError.operationFailed("Não foi possível desenhar a imagem.")
        }
        ctx.draw(img, in: CGRect(x: 0, y: 0, width: Double(w), height: Double(h)))
        return (w, h, pb)
    default:
        throw VisionError.invalidImage("Não foi possível ler a imagem.")
    }
}

/// amplia (ou reduz) uma máscara float32 para o tamanho dado, pelo vizinho mais próximo
internal func _vnEscalar(_ m: CVPixelBuffer, larguraImagem w: Int, alturaImagem h: Int) throws -> CVPixelBuffer {
    let mw = CVPixelBufferGetWidth(m), mh = CVPixelBufferGetHeight(m)
    var out: CVPixelBuffer? = nil
    let st = CVPixelBufferCreate(nil, w, h, 0x4C30_3066, nil, &out)
    guard st == 0, let r = out, mw > 0, mh > 0 else { throw VisionError.pixelBufferCreationFailed(st) }
    _ = CVPixelBufferLockBaseAddress(m, 1); _ = CVPixelBufferLockBaseAddress(r, 0)
    defer { _ = CVPixelBufferUnlockBaseAddress(r, 0); _ = CVPixelBufferUnlockBaseAddress(m, 1) }
    guard let s = CVPixelBufferGetBaseAddress(m), let d = CVPixelBufferGetBaseAddress(r) else { return r }
    let sb = CVPixelBufferGetBytesPerRow(m), db = CVPixelBufferGetBytesPerRow(r)
    for y in 0..<h {
        let sy = min(mh - 1, y * mh / max(h, 1))
        let ls = (s + sy * sb).assumingMemoryBound(to: Float.self), ld = (d + y * db).assumingMemoryBound(to: Float.self)
        for x in 0..<w { ld[x] = ls[min(mw - 1, x * mw / max(w, 1))] }
    }
    return r
}

internal func _vnMascarar(_ h: ImageRequestHandler, _ mascara: CVPixelBuffer, recortar: Bool) throws -> CVPixelBuffer {
    let (w, hh, img) = try _vnImagemDoHandler(h)
    let m = try _vnEscalar(mascara, larguraImagem: w, alturaImagem: hh)
    _ = CVPixelBufferLockBaseAddress(img, 1); _ = CVPixelBufferLockBaseAddress(m, 1)
    defer { _ = CVPixelBufferUnlockBaseAddress(m, 1); _ = CVPixelBufferUnlockBaseAddress(img, 1) }
    guard let si = CVPixelBufferGetBaseAddress(img), let sm = CVPixelBufferGetBaseAddress(m) else {
        throw VisionError.invalidOperation("Imagem sem dados.")
    }
    let ib = CVPixelBufferGetBytesPerRow(img), mb = CVPixelBufferGetBytesPerRow(m)
    var x0 = 0, y0 = 0, x1 = w - 1, y1 = hh - 1
    if recortar {
        x0 = w; y0 = hh; x1 = -1; y1 = -1
        for y in 0..<hh {
            let lm = (sm + y * mb).assumingMemoryBound(to: Float.self)
            for x in 0..<w where lm[x] > 0 { x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y) }
        }
        if x1 < x0 { x0 = 0; y0 = 0; x1 = 0; y1 = 0 }
    }
    let ow = x1 - x0 + 1, oh = y1 - y0 + 1
    var out: CVPixelBuffer? = nil
    let st = CVPixelBufferCreate(nil, ow, oh, 0x4247_5241, nil, &out)
    guard st == 0, let r = out else { throw VisionError.pixelBufferCreationFailed(st) }
    _ = CVPixelBufferLockBaseAddress(r, 0)
    defer { _ = CVPixelBufferUnlockBaseAddress(r, 0) }
    guard let d = CVPixelBufferGetBaseAddress(r) else { return r }
    let db = CVPixelBufferGetBytesPerRow(r)
    for y in 0..<oh {
        let li = (si + (y + y0) * ib).assumingMemoryBound(to: UInt8.self)
        let lm = (sm + (y + y0) * mb).assumingMemoryBound(to: Float.self)
        let ld = (d + y * db).assumingMemoryBound(to: UInt8.self)
        for x in 0..<ow {
            let a = max(0, min(1, lm[x + x0]))
            for k in 0..<4 { ld[x * 4 + k] = UInt8((Float(li[(x + x0) * 4 + k]) * a).rounded()) }
        }
    }
    return r
}

// ---------------------------------------------------------------- documento detectado

public struct DetectedDocumentObservation : VisionObservation, QuadrilateralProviding {
    internal var _c: _VNComum
    public var globalSegmentationMask: PixelBufferObservation
    public var topLeft: NormalizedPoint
    public var topRight: NormalizedPoint
    public var bottomRight: NormalizedPoint
    public var bottomLeft: NormalizedPoint
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String { "DetectedDocumentObservation(confidence: \(confidence), boundingBox: \(boundingBox))" }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
}
extension DetectedDocumentObservation {
    /// o libSystem detecta o documento pelo maior quadrilátero (vision_req2.c) e não produz máscara: a máscara global
    /// é o quadrilátero rasterizado, em float32 ('L00f') de 256 x 256
    public init?(_ observation: VNRectangleObservation) {
        let d: RequestDescriptor = .detectDocumentSegmentationRequest(.revision1)
        let q = [_vnP(observation.topLeft), _vnP(observation.topRight), _vnP(observation.bottomRight), _vnP(observation.bottomLeft)]
        guard let m = _vnMascaraQuad(q, lado: 256) else { return nil }
        _c = _VNComum(observation, d)
        globalSegmentationMask = PixelBufferObservation(buffer: m, nome: nil, comum: _VNComum(observation, d))
        topLeft = q[0]; topRight = q[1]; bottomRight = q[2]; bottomLeft = q[3]
    }
}
/// máscara float32 com 1 dentro do quadrilátero convexo (origem embaixo à esquerda, como as coordenadas do Vision)
internal func _vnMascaraQuad(_ q: [NormalizedPoint], lado: Int) -> CVPixelBuffer? {
    var out: CVPixelBuffer? = nil
    guard CVPixelBufferCreate(nil, lado, lado, 0x4C30_3066, nil, &out) == 0, let m = out else { return nil }
    _ = CVPixelBufferLockBaseAddress(m, 0)
    defer { _ = CVPixelBufferUnlockBaseAddress(m, 0) }
    guard let base = CVPixelBufferGetBaseAddress(m) else { return m }
    let bpr = CVPixelBufferGetBytesPerRow(m)
    let p = q.map { (_vnD($0.x), _vnD($0.y)) }
    func orient(_ a: (Double, Double), _ b: (Double, Double), _ x: Double, _ y: Double) -> Double {
        (b.0 - a.0) * (y - a.1) - (b.1 - a.1) * (x - a.0)
    }
    for linha in 0..<lado {
        let y = 1 - (Double(linha) + 0.5) / Double(lado)
        let d = (base + linha * bpr).assumingMemoryBound(to: Float.self)
        for col in 0..<lado {
            let x = (Double(col) + 0.5) / Double(lado)
            var pos = false, neg = false
            for i in 0..<p.count {
                let v = orient(p[i], p[(i + 1) % p.count], x, y)
                if v > 0 { pos = true } else if v < 0 { neg = true }
            }
            d[col] = pos && neg ? 0 : 1
        }
    }
    return m
}
