// mOS — overlay Swift do Vision, onda 14: o que pede o CoreML Swift, o DataDetection e o CoreImage do mOS.
//  - TextObservation.init(_: VNTextObservation): a conversão da observação ObjC (o libSystem não cria nenhuma: o
//    detector de retângulos de texto não tem classe ObjC, mas a que vier de fora é convertida).
//  - keypoints de HumanBodyPoseObservation e HumanHandPoseObservation: o MLMultiArray Float32 de forma [1, 3, N]
//    (x, y e confiança de cada junta, na ordem fixa do Vision; a junta não detectada fica com zeros), a entrada dos
//    classificadores de ação e de pose do Create ML.
//  - DocumentObservation.Container.DataDetectorMatch e Text.detectedData: os achados do DataDetection do mOS no texto
//    do bloco, cada um com a região do trecho no documento.
//  - CoreMLFeatureValueObservation: a observação de um atributo de saída de um modelo (MLSendableFeatureValue), com o
//    Codable do valor; o CoreMLRequest passa a converter as VNCoreMLFeatureValueObservation que o libSystem der.
//  - applyTransform(to:) das observações de alinhamento: a translação aplica a afim na CIImage; a homografia aplica a
//    afim quando a matriz é afim e, quando é projetiva, desenha a imagem pela CIContext do CoreImage do mOS e reamostra
//    cada pixel pela inversa da homografia (o CoreImage do mOS não tem o filtro de perspectiva).
@_exported import Vision
import CoreML
@_spi(mOS) import DataDetection
import Foundation
import CoreGraphics
import CoreMedia
import ObjectiveC
import simd

// ---------------------------------------------------------------- TextObservation

extension TextObservation {
    public init(_ observation: VNTextObservation) {
        let d: RequestDescriptor = .detectTextRectanglesRequest(.revision1)
        let caixas: [RectangleObservation]? = observation.characterBoxes.map { a in
            _vnArray(a as NSArray, as: VNRectangleObservation.self).map { RectangleObservation($0, descritor: d) }
        }
        self.init(observation, caracteres: caixas, descritor: d)
    }
}

// ---------------------------------------------------------------- keypoints

/// o MLMultiArray Float32 [1, 3, N] das juntas: linha 0 = x, 1 = y, 2 = confiança (zeros na junta ausente)
internal func _vnKeypoints(_ juntas: [Joint?]) throws -> MLMultiArray {
    let n = juntas.count
    let forma = _vnNSArray([NSNumber(value: 1), NSNumber(value: 3), NSNumber(value: n)])
    let m = try MLMultiArray(shape: forma, dataType: .float32)
    let p = m.dataPointer.bindMemory(to: Float.self, capacity: 3 * n)
    for (i, j) in juntas.enumerated() {
        p[i] = j.map { Float(_vnD($0.location.x)) } ?? 0
        p[n + i] = j.map { Float(_vnD($0.location.y)) } ?? 0
        p[2 * n + i] = j?.confidence ?? 0
    }
    return m
}

extension HumanBodyPoseObservation {
    /// as 18 juntas na ordem do Vision (a raiz fica de fora)
    internal static let _vnOrdemKeypoints: [JointName] = [
        .nose, .neck, .rightShoulder, .rightElbow, .rightWrist, .leftShoulder, .leftElbow, .leftWrist,
        .rightHip, .rightKnee, .rightAnkle, .leftHip, .leftKnee, .leftAnkle, .rightEye, .leftEye, .rightEar, .leftEar,
    ]
    public var keypoints: MLMultiArray {
        get throws { try _vnKeypoints(Self._vnOrdemKeypoints.map { joint(for: $0) }) }
    }
}

extension HumanHandPoseObservation {
    /// as 21 juntas na ordem do Vision: o pulso e, de cada dedo, da base à ponta
    internal static let _vnOrdemKeypoints: [JointName] = [
        .wrist, .thumbCMC, .thumbMP, .thumbIP, .thumbTip, .indexMCP, .indexPIP, .indexDIP, .indexTip,
        .middleMCP, .middlePIP, .middleDIP, .middleTip, .ringMCP, .ringPIP, .ringDIP, .ringTip,
        .littleMCP, .littlePIP, .littleDIP, .littleTip,
    ]
    public var keypoints: MLMultiArray {
        get throws { try _vnKeypoints(Self._vnOrdemKeypoints.map { joint(for: $0) }) }
    }
}

// ---------------------------------------------------------------- dados reconhecidos no texto de um documento

extension DocumentObservation.Container {
    public struct DataDetectorMatch : BoundingRegionProviding, Sendable, Equatable, Hashable, Codable {
        internal let _achado: DataDetector.Match
        internal let _regiao: _VNContorno
        public var match: DataDetector.Match { _achado }
        public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _regiao) }
        internal init(achado: DataDetector.Match, regiao: _VNContorno) { _achado = achado; _regiao = regiao }
    }
}

extension DocumentObservation.Container.Text {
    /// os links, e-mails, telefones, endereços, datas, valores... do texto do bloco, cada um com a região do trecho
    /// (a do bloco inteiro quando o trecho não tem caixa própria)
    public var detectedData: [DocumentObservation.Container.DataDetectorMatch] {
        let t = transcript
        return t._mosDataDetectorMatches().map { m in
            let r = m.range.flatMap { boundingRegion(for: $0) } ?? boundingRegion
            return DocumentObservation.Container.DataDetectorMatch(achado: m, regiao: r._c)
        }
    }
}

// ---------------------------------------------------------------- CoreMLFeatureValueObservation

public struct CoreMLFeatureValueObservation : VisionObservation {
    public let featureName: String
    public let featureValue: MLSendableFeatureValue
    public let uuid: UUID
    public let confidence: Float
    public let timeRange: CMTimeRange?
    public let originatingRequestDescriptor: RequestDescriptor?
    public var description: String {
        "CoreMLFeatureValueObservation(featureName: \(featureName), featureValue: \(featureValue), confidence: \(confidence))"
    }
    internal init(nome: String, valor: MLSendableFeatureValue, comum c: _VNComum) {
        featureName = nome; featureValue = valor
        uuid = c.uuid; confidence = c.confianca; timeRange = c.faixa?.r; originatingRequestDescriptor = c.descritor
    }
    public static func == (a: CoreMLFeatureValueObservation, b: CoreMLFeatureValueObservation) -> Bool {
        a.uuid == b.uuid && a.featureName == b.featureName && a.featureValue == b.featureValue
            && a.confidence == b.confidence && a.originatingRequestDescriptor == b.originatingRequestDescriptor
            && a.timeRange.map { _VNFaixa($0) } == b.timeRange.map { _VNFaixa($0) }
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(uuid)
        hasher.combine(featureName)
        hasher.combine(confidence)
        hasher.combine(originatingRequestDescriptor)
    }
}

/// o valor de um atributo em forma codificável (o MLSendableFeatureValue não é Codable)
private enum _VNValorAtributo: Codable {
    case indefinido(Int)
    case inteiro(Int)
    case real(Double)
    case texto(String)
    case textos([String])
    case dicTexto([String: Double])
    case dicInteiro([Int: Double])
    case matriz(forma: [Int], escalares: [Double], tipo: Int)

    init(_ v: MLSendableFeatureValue) {
        if v.isUndefined { self = .indefinido(Int(v.type.rawValue)); return }
        if let x = v.integerValue { self = .inteiro(x); return }
        if let x = v.doubleValue { self = .real(x); return }
        if let x = v.stringValue { self = .texto(x); return }
        if let x = v.stringArrayValue { self = .textos(x); return }
        if let x = v.stringDictionaryValue { self = .dicTexto(x); return }
        if let x = v.integerDictionaryValue { self = .dicInteiro(x); return }
        if v.isShapedArray {
            if let a = v.shapedArrayValue(of: Double.self) {
                self = .matriz(forma: a.shape, escalares: a.scalars, tipo: Int(MLMultiArrayDataType.float64.rawValue)); return
            }
            if let a = v.shapedArrayValue(of: Float.self) {
                self = .matriz(forma: a.shape, escalares: a.scalars.map { Double($0) }, tipo: Int(MLMultiArrayDataType.float32.rawValue)); return
            }
            if let a = v.shapedArrayValue(of: Int32.self) {
                self = .matriz(forma: a.shape, escalares: a.scalars.map { Double($0) }, tipo: Int(MLMultiArrayDataType.int32.rawValue)); return
            }
        }
        self = .indefinido(Int(v.type.rawValue))
    }
    var valor: MLSendableFeatureValue {
        switch self {
        case .indefinido(let t): return MLSendableFeatureValue(undefined: MLFeatureType(rawValue: t) ?? .invalid)
        case .inteiro(let x): return MLSendableFeatureValue(x)
        case .real(let x): return MLSendableFeatureValue(x)
        case .texto(let x): return MLSendableFeatureValue(x)
        case .textos(let x): return MLSendableFeatureValue(x)
        case .dicTexto(let x): return MLSendableFeatureValue(x)
        case .dicInteiro(let x): return MLSendableFeatureValue(x)
        case .matriz(let forma, let esc, let tipo):
            if tipo == Int(MLMultiArrayDataType.float32.rawValue) {
                return MLSendableFeatureValue(MLShapedArray<Float>(scalars: esc.map { Float($0) }, shape: forma))
            }
            if tipo == Int(MLMultiArrayDataType.int32.rawValue) {
                return MLSendableFeatureValue(MLShapedArray<Int32>(scalars: esc.map { Int32($0) }, shape: forma))
            }
            return MLSendableFeatureValue(MLShapedArray<Double>(scalars: esc, shape: forma))
        }
    }
}

extension CoreMLFeatureValueObservation : Codable {
    private enum CodingKeys: String, CodingKey {
        case featureName, featureValue, uuid, confidence, timeRange, originatingRequestDescriptor
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(featureName, forKey: .featureName)
        try c.encode(_VNValorAtributo(featureValue), forKey: .featureValue)
        try c.encode(uuid, forKey: .uuid)
        try c.encode(confidence, forKey: .confidence)
        try c.encodeIfPresent(timeRange.map { _VNFaixa($0) }, forKey: .timeRange)
        try c.encodeIfPresent(originatingRequestDescriptor, forKey: .originatingRequestDescriptor)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        featureName = try c.decode(String.self, forKey: .featureName)
        featureValue = try c.decode(_VNValorAtributo.self, forKey: .featureValue).valor
        uuid = try c.decode(UUID.self, forKey: .uuid)
        confidence = try c.decode(Float.self, forKey: .confidence)
        timeRange = try c.decodeIfPresent(_VNFaixa.self, forKey: .timeRange)?.r
        originatingRequestDescriptor = try c.decodeIfPresent(RequestDescriptor.self, forKey: .originatingRequestDescriptor)
    }
}

extension CoreMLFeatureValueObservation {
    /// nil quando o valor do atributo não tem forma Sendable (imagem, sequência que não é de textos)
    public init?(_ observation: VNCoreMLFeatureValueObservation) {
        self.init(observation, descritor: .coreMLRequest(.revision1))
    }
    internal init?(_ o: VNCoreMLFeatureValueObservation, descritor: RequestDescriptor?) {
        guard let fv = o.featureValue, let v = MLSendableFeatureValue(fv) else { return nil }
        self.init(nome: _vnStr(o.featureName), valor: v, comum: _VNComum(o, descritor))
    }
}

// ---------------------------------------------------------------- applyTransform(to:)

extension ImageTranslationAlignmentObservation {
    /// a imagem deslocada pela translação do alinhamento
    public func applyTransform(to ciImage: CIImage) -> CIImage {
        ciImage.transformed(by: alignmentTransform)
    }
}

/// a CIContext do CoreImage do mOS, procurada pelo nome (o Vision não liga no CoreImage)
@objc private protocol _VNContextoCI {
    @objc(render:toBitmap:rowBytes:bounds:format:colorSpace:)
    func render(_ image: CIImage, toBitmap data: UnsafeMutableRawPointer, rowBytes: Int, bounds: CGRect,
                format: Int32, colorSpace: AnyObject?)
}
/// kCIFormatARGB8 do SDK: A, R, G, B por pixel
private let _vnFormatoARGB8: Int32 = 23

extension ImageHomographicAlignmentObservation {
    /// a imagem levada pela homografia do alinhamento para o quadro da imagem de referência
    public func applyTransform(to ciImage: CIImage) -> CIImage {
        let h = warpTransform
        let c0 = h.columns.0, c1 = h.columns.1, c2 = h.columns.2
        if c0.z == 0 && c1.z == 0 && c2.z != 0 {
            let s = CGFloat(c2.z)
            let t = CGAffineTransform(a: CGFloat(c0.x) / s, b: CGFloat(c0.y) / s, c: CGFloat(c1.x) / s,
                                      d: CGFloat(c1.y) / s, tx: CGFloat(c2.x) / s, ty: CGFloat(c2.y) / s)
            return ciImage.transformed(by: t)
        }
        return _vnPerspectiva(ciImage, h) ?? ciImage
    }
}

/// a homografia projetiva aplicada pixel a pixel (amostragem bilinear da imagem de origem pela inversa); nil quando a
/// imagem não pode ser desenhada (extensão vazia ou infinita, sem CoreImage) ou a matriz não tem inversa
private func _vnPerspectiva(_ img: CIImage, _ h: matrix_float3x3) -> CIImage? {
    let e = img.extent
    guard !e.isEmpty, !e.isInfinite, e.width <= 16384, e.height <= 16384 else { return nil }
    let hd = matrix_double3x3(columns: (SIMD3<Double>(h.columns.0), SIMD3<Double>(h.columns.1), SIMD3<Double>(h.columns.2)))
    guard abs(hd.determinant) > 1e-12 else { return nil }
    let inv = hd.inverse
    func leva(_ x: Double, _ y: Double) -> SIMD2<Double>? {
        let q = hd * SIMD3<Double>(x, y, 1)
        guard abs(q.z) > 1e-12 else { return nil }
        return SIMD2(q.x / q.z, q.y / q.z)
    }
    // a caixa da imagem levada (os quatro cantos)
    var x0 = Double.infinity, y0 = Double.infinity, x1 = -Double.infinity, y1 = -Double.infinity
    for (x, y) in [(e.minX, e.minY), (e.maxX, e.minY), (e.maxX, e.maxY), (e.minX, e.maxY)] {
        guard let p = leva(Double(x), Double(y)) else { return nil }
        x0 = min(x0, p.x); y0 = min(y0, p.y); x1 = max(x1, p.x); y1 = max(y1, p.y)
    }
    let ox = floor(x0), oy = floor(y0)
    let w = Int(ceil(x1) - ox), hh = Int(ceil(y1) - oy)
    guard w > 0, hh > 0, w <= 16384, hh <= 16384 else { return nil }
    // a origem desenhada em ARGB8 (linha 0 = topo, como na CIContext)
    guard let classe = objc_lookUpClass("CIContext") as? NSObject.Type else { return nil }
    let ctx = unsafeBitCast(classe.init(), to: _VNContextoCI.self)
    let sw = Int(e.width.rounded(.up)), sh = Int(e.height.rounded(.up))
    var fonte = [UInt8](repeating: 0, count: sw * sh * 4)
    fonte.withUnsafeMutableBytes { b in
        ctx.render(img, toBitmap: b.baseAddress!, rowBytes: sw * 4,
                   bounds: CGRect(x: e.minX, y: e.minY, width: CGFloat(sw), height: CGFloat(sh)),
                   format: _vnFormatoARGB8, colorSpace: nil)
    }
    var saida = [UInt8](repeating: 0, count: w * hh * 4)
    let ex = Double(e.minX), ey = Double(e.minY)
    @inline(__always) func px(_ i: Int, _ j: Int, _ k: Int) -> Double { Double(fonte[(j * sw + i) * 4 + k]) }
    for r in 0..<hh {
        let y = oy + Double(hh - r) - 0.5                       // a linha r, de cima para baixo
        for col in 0..<w {
            let x = ox + Double(col) + 0.5
            let q = inv * SIMD3<Double>(x, y, 1)
            guard abs(q.z) > 1e-12 else { continue }
            // coordenadas na imagem de origem, em pixels a partir do canto de cima à esquerda
            let sx = q.x / q.z - ex - 0.5
            let sy = Double(sh) - (q.y / q.z - ey) - 0.5
            guard sx > -1, sy > -1, sx < Double(sw), sy < Double(sh) else { continue }
            let ix = Int(floor(sx)), iy = Int(floor(sy))
            let fx = sx - Double(ix), fy = sy - Double(iy)
            let o = (r * w + col) * 4
            for k in 0..<4 {
                var acc = 0.0
                for (dx, dy, peso) in [(0, 0, (1 - fx) * (1 - fy)), (1, 0, fx * (1 - fy)), (0, 1, (1 - fx) * fy), (1, 1, fx * fy)] {
                    let i = ix + dx, j = iy + dy
                    if i >= 0, j >= 0, i < sw, j < sh { acc += px(i, j, k) * peso }
                }
                saida[o + k] = UInt8(max(0, min(255, acc.rounded())))
            }
        }
    }
    let dados = saida.withUnsafeBytes { Data($0) }._bridgeToObjectiveC()
    guard let nova = type(of: img)._vnmosImagem(bitmapData: dados, bytesPerRow: w * 4,
                                                size: CGSize(width: w, height: hh), format: _vnFormatoARGB8,
                                                colorSpace: nil) else { return nil }
    return nova.transformed(by: CGAffineTransform(a: 1, b: 0, c: 0, d: 1, tx: CGFloat(ox), ty: CGFloat(oy)))
}
