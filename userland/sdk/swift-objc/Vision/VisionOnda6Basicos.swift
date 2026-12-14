// mOS — overlay Swift do Vision (a API Swift do macOS 15+: pedidos como structs, ImageRequestHandler, observações
// como valores). No SDK da Apple ele mora no binário do framework (/System/Library/Frameworks/Vision.framework);
// tools/build-swift-overlays-sdk.sh. Assinaturas do .swiftinterface do SDK, para os nomes mangled saírem iguais; por
// baixo, as classes VN* do libSystem (userland/libsystem/vision*.c), declaradas em include/Vision_mos.h.
// Comportamento: o que o libSystem calcula de verdade (códigos de barras, retângulos, horizonte, registro de imagem,
// fluxo óptico, trajetórias, contornos, saliência, máscaras, impressão digital da imagem) sai daqui; os pedidos que pedem
// um modelo treinado que o mOS não tem devolvem a lista vazia (faces, texto, classificação, humanos) ou lançam o
// VisionError.unsupportedRequest que o libSystem informa (código 19 do VNErrorDomain), como o Vision num aparelho sem o
// recurso.
// Este arquivo: os auxiliares internos, a geometria normalizada, os enums simples, VisionError, Joint e Joint3D.
// Os protocolos, os descritores, os handlers e o VideoProcessor estão em VisionOnda6Protocolos.swift; as observações em
// VisionOnda6Observacoes*.swift; os pedidos em VisionOnda6Pedidos*.swift; as extensões das classes VN* em
// VisionOnda6Legado.swift.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia
import simd

// ---------------------------------------------------------------- auxiliares (o importador desta variante não faz a
// ponte NSArray/NSString/NSUUID/NSData <-> tipos Swift sozinho nas APIs ObjC)

@inline(__always) internal func _vnArray<T>(_ a: NSArray?, as: T.Type = T.self) -> [T] {
    guard let a = a else { return [] }
    var r: [T] = []
    r.reserveCapacity(a.count)
    for i in 0..<a.count { if let x = a.object(at: i) as? T { r.append(x) } }
    return r
}
@inline(__always) internal func _vnNSArray(_ items: [AnyObject]) -> NSArray {
    items.withUnsafeBufferPointer { b in
        NSArray(objects: UnsafePointer<AnyObject>(b.baseAddress ?? UnsafePointer(bitPattern: 8)!), count: b.count)
    }
}
@inline(__always) internal func _vnStr(_ s: NSString?) -> String {
    guard let s = s else { return "" }
    return String._unconditionallyBridgeFromObjectiveC(s)
}
@inline(__always) internal func _vnNS(_ s: String) -> NSString { s._bridgeToObjectiveC() }
@inline(__always) internal func _vnStrings(_ a: NSArray?) -> [String] { _vnArray(a, as: NSString.self).map { _vnStr($0) } }
@inline(__always) internal func _vnNSStrings(_ a: [String]) -> NSArray { _vnNSArray(a.map { _vnNS($0) }) }
@inline(__always) internal func _vnUUID(_ u: NSUUID?) -> UUID {
    guard let u = u else { return UUID() }
    return UUID._unconditionallyBridgeFromObjectiveC(u)
}
@inline(__always) internal func _vnD(_ v: CGFloat) -> Double { Double(v) }

/// CMTimeRange de uma observação do libSystem: imagem parada (duração zero) vira nil, como na Swift API da Apple
internal func _vnFaixa(_ r: CMTimeRange) -> _VNFaixa? {
    if r.duration.value == 0 && r.start.value == 0 { return nil }
    return _VNFaixa(r)
}

/// VNErrorDomain (com.apple.vis) -> VisionError, pelo código VNErrorCode
internal func _vnErro(_ e: NSError?) -> VisionError {
    guard let e = e else { return .internalError("A operação falhou sem informar o erro.") }
    let m = _vnStr(e.localizedDescription)
    switch e.code {
    case 1: return .requestCancelled(m)
    case 2: return .invalidFormat(m)
    case 3: return .operationFailed(m)
    case 4: return .outOfBoundsError(m)
    case 5, 7, 14: return .invalidArgument(m)
    case 6: return .ioError(m)
    case 8, 19: return .unsupportedRequest(m)
    case 10: return .outOfMemory(m)
    case 12: return .invalidOperation(m)
    case 13: return .invalidImage(m)
    case 15: return .invalidModel(m)
    case 16: return .unsupportedRevision(m)
    case 17: return .dataUnavailable(m)
    case 18: return .timeStampNotFound(m)
    case 20: return .timeout(m)
    case 21: return .unsupportedComputeStage(m)
    case 22: return .unsupportedComputeDevice(m)
    default: return .internalError(m)
    }
}

// ---------------------------------------------------------------- invólucros Codable/Hashable internos para os tipos
// que não são Codable no mOS (CMTimeRange, matrizes simd, CVPixelBuffer): as observações guardam estes e expõem os
// tipos do SDK em propriedades calculadas (mesmo nome mangled: getter + descritor da propriedade)

internal struct _VNFaixa: Hashable, Codable, @unchecked Sendable {
    var r: CMTimeRange
    init(_ r: CMTimeRange) { self.r = r }
    private enum CodingKeys: String, CodingKey { case sv, ss, sf, se, dv, ds, df, de }
    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let s = CMTime(value: try c.decode(Int64.self, forKey: .sv), timescale: try c.decode(Int32.self, forKey: .ss),
                       flags: try c.decode(UInt32.self, forKey: .sf), epoch: try c.decode(Int64.self, forKey: .se))
        let d = CMTime(value: try c.decode(Int64.self, forKey: .dv), timescale: try c.decode(Int32.self, forKey: .ds),
                       flags: try c.decode(UInt32.self, forKey: .df), epoch: try c.decode(Int64.self, forKey: .de))
        r = CMTimeRange(start: s, duration: d)
    }
    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(r.start.value, forKey: .sv); try c.encode(r.start.timescale, forKey: .ss)
        try c.encode(r.start.flags, forKey: .sf); try c.encode(r.start.epoch, forKey: .se)
        try c.encode(r.duration.value, forKey: .dv); try c.encode(r.duration.timescale, forKey: .ds)
        try c.encode(r.duration.flags, forKey: .df); try c.encode(r.duration.epoch, forKey: .de)
    }
    static func == (a: _VNFaixa, b: _VNFaixa) -> Bool { a.r == b.r }
    func hash(into h: inout Hasher) { r.hash(into: &h) }
}

internal struct _VNMatriz4: Hashable, Codable, @unchecked Sendable {
    var m: simd_float4x4
    init(_ m: simd_float4x4) { self.m = m }
    static var identidade: _VNMatriz4 {
        _VNMatriz4(simd_float4x4(columns: (SIMD4<Float>(1, 0, 0, 0), SIMD4<Float>(0, 1, 0, 0),
                                           SIMD4<Float>(0, 0, 1, 0), SIMD4<Float>(0, 0, 0, 1))))
    }
    var valores: [Float] {
        let c = m.columns
        return [c.0.x, c.0.y, c.0.z, c.0.w, c.1.x, c.1.y, c.1.z, c.1.w,
                c.2.x, c.2.y, c.2.z, c.2.w, c.3.x, c.3.y, c.3.z, c.3.w]
    }
    init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        var v: [Float] = []
        for _ in 0..<16 { v.append(try c.decode(Float.self)) }
        m = simd_float4x4(columns: (SIMD4<Float>(v[0], v[1], v[2], v[3]), SIMD4<Float>(v[4], v[5], v[6], v[7]),
                                    SIMD4<Float>(v[8], v[9], v[10], v[11]), SIMD4<Float>(v[12], v[13], v[14], v[15])))
    }
    func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        for x in valores { try c.encode(x) }
    }
    static func == (a: _VNMatriz4, b: _VNMatriz4) -> Bool { a.valores == b.valores }
    func hash(into h: inout Hasher) { h.combine(valores) }
}

internal struct _VNMatriz3: Hashable, Codable, @unchecked Sendable {
    var m: simd_float3x3
    init(_ m: simd_float3x3) { self.m = m }
    var valores: [Float] {
        let c = m.columns
        return [c.0.x, c.0.y, c.0.z, c.1.x, c.1.y, c.1.z, c.2.x, c.2.y, c.2.z]
    }
    init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        var v: [Float] = []
        for _ in 0..<9 { v.append(try c.decode(Float.self)) }
        m = simd_float3x3(columns: (SIMD3<Float>(v[0], v[1], v[2]), SIMD3<Float>(v[3], v[4], v[5]),
                                    SIMD3<Float>(v[6], v[7], v[8])))
    }
    func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        for x in valores { try c.encode(x) }
    }
    static func == (a: _VNMatriz3, b: _VNMatriz3) -> Bool { a.valores == b.valores }
    func hash(into h: inout Hasher) { h.combine(valores) }
}

/// CVPixelBuffer guardado numa observação: igualdade por identidade; codificado com as dimensões, o formato e os bytes
internal struct _VNBuffer: Hashable, Codable, @unchecked Sendable {
    let pb: CVPixelBuffer
    init(_ pb: CVPixelBuffer) { self.pb = pb }
    private enum CodingKeys: String, CodingKey { case w, h, f, bpr, bytes }
    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let w = try c.decode(Int.self, forKey: .w), h = try c.decode(Int.self, forKey: .h)
        let f = try c.decode(UInt32.self, forKey: .f), bpr = try c.decode(Int.self, forKey: .bpr)
        let bytes = try c.decode(Data.self, forKey: .bytes)
        var out: CVPixelBuffer? = nil
        let st = CVPixelBufferCreate(nil, w, h, f, nil, &out)
        guard st == 0, let novo = out else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                                                                    debugDescription: "CVPixelBufferCreate falhou (\(st))"))
        }
        _ = CVPixelBufferLockBaseAddress(novo, 0)
        if let base = CVPixelBufferGetBaseAddress(novo) {
            let dbpr = CVPixelBufferGetBytesPerRow(novo)
            let linha = min(bpr, dbpr)
            bytes.withUnsafeBytes { (raw: UnsafeRawBufferPointer) in
                guard let src = raw.baseAddress else { return }
                for y in 0..<h where (y + 1) * bpr <= raw.count {
                    (base + y * dbpr).copyMemory(from: src + y * bpr, byteCount: linha)
                }
            }
        }
        _ = CVPixelBufferUnlockBaseAddress(novo, 0)
        pb = novo
    }
    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        let w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb), bpr = CVPixelBufferGetBytesPerRow(pb)
        try c.encode(w, forKey: .w); try c.encode(h, forKey: .h)
        try c.encode(CVPixelBufferGetPixelFormatType(pb), forKey: .f); try c.encode(bpr, forKey: .bpr)
        _ = CVPixelBufferLockBaseAddress(pb, 1)
        var d = Data()
        if let base = CVPixelBufferGetBaseAddress(pb) { d = Data(bytes: base, count: bpr * h) }
        _ = CVPixelBufferUnlockBaseAddress(pb, 1)
        try c.encode(d, forKey: .bytes)
    }
    static func == (a: _VNBuffer, b: _VNBuffer) -> Bool { a.pb === b.pb }
    func hash(into h: inout Hasher) { h.combine(ObjectIdentifier(pb)) }
}

/// lê um float de um CVPixelBuffer de um ou dois canais float32 ('L00f', '2C0f'), com o ponto normalizado (origem
/// embaixo à esquerda, como no Vision)
internal func _vnLerFloat(_ pb: CVPixelBuffer, _ p: NormalizedPoint, canal: Int, canais: Int) -> Float {
    let w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb)
    guard w > 0, h > 0 else { return 0 }
    let x = min(w - 1, max(0, Int(_vnD(p.x) * Double(w))))
    let y = min(h - 1, max(0, Int((1 - _vnD(p.y)) * Double(h))))
    _ = CVPixelBufferLockBaseAddress(pb, 1)
    defer { _ = CVPixelBufferUnlockBaseAddress(pb, 1) }
    guard let base = CVPixelBufferGetBaseAddress(pb) else { return 0 }
    let linha = base + y * CVPixelBufferGetBytesPerRow(pb)
    return linha.assumingMemoryBound(to: Float.self)[x * canais + canal]
}

// ---------------------------------------------------------------- de onde vem a imagem de um pedido

internal enum _VNAlvo: @unchecked Sendable {
    case cg(CGImage)
    case pb(CVPixelBuffer)
    case url(URL)
    case data(Data)
    case ci(CIImage)
    case sb(CMSampleBuffer)
}

internal func _vnHandler(_ a: _VNAlvo, _ o: CGImagePropertyOrientation?) -> VNImageRequestHandler {
    let op = NSDictionary()
    let ori = o ?? .up
    switch a {
    case .cg(let i): return VNImageRequestHandler(cgImage: i, orientation: ori, options: op)
    case .pb(let p): return VNImageRequestHandler(cvPixelBuffer: p, orientation: ori, options: op)
    case .sb(let s): return VNImageRequestHandler(cmSampleBuffer: s, orientation: ori, options: op)
    case .data(let d): return VNImageRequestHandler(data: d._bridgeToObjectiveC(), orientation: ori, options: op)
    case .url(let u): return VNImageRequestHandler(url: u._bridgeToObjectiveC(), orientation: ori, options: op)
    case .ci(let c): return VNImageRequestHandler(ciImage: c, options: op)
    }
}

/// roda os pedidos ObjC sobre a imagem; uma lista vazia só confere se a imagem é legível (VNErrorInvalidImage)
internal func _vnExecutar(_ pedidos: [VNRequest], _ a: _VNAlvo, _ o: CGImagePropertyOrientation?) throws {
    let h = _vnHandler(a, o)
    var e: NSError? = nil
    if !h.perform(_vnNSArray(pedidos), error: &e) { throw _vnErro(e) }
}

/// imagem de referência de um pedido com alvo (registro de imagem): o libSystem aceita CGImage e CVPixelBuffer
internal func _vnImagemAlvo(_ a: _VNAlvo) throws -> _VNAlvo {
    switch a {
    case .cg, .pb: return a
    case .sb(let s):
        guard let pb = CMSampleBufferGetImageBuffer(s) else { throw VisionError.invalidImage("A amostra não tem quadro de imagem.") }
        return .pb(pb)
    case .data(let d):
        if let src = VNMOSCGImageSourceCreateWithData(d._bridgeToObjectiveC(), nil),
           let img = VNMOSCGImageSourceCreateImageAtIndex(src, 0, nil) { return .cg(img) }
        throw VisionError.invalidImage("Não foi possível ler a imagem.")
    case .url(let u):
        if let caminho = u._bridgeToObjectiveC().path, let d = NSData._vnmosLer(arquivo: caminho),
           let src = VNMOSCGImageSourceCreateWithData(d, nil),
           let img = VNMOSCGImageSourceCreateImageAtIndex(src, 0, nil) { return .cg(img) }
        throw VisionError.invalidImage("Não foi possível ler a imagem.")
    case .ci:
        // o CIImage do mOS não tem pixels (o CoreImage não está aqui): o mesmo erro do VNImageRequestHandler
        throw VisionError.invalidImage("Não foi possível ler a imagem.")
    }
}

// ---------------------------------------------------------------- geometria normalizada

public enum CoordinateOrigin {
    case upperLeft
    case lowerLeft
}
extension CoordinateOrigin: Equatable {}
extension CoordinateOrigin: Hashable {}

public struct NormalizedPoint : Hashable, Equatable, Codable, Sendable, CustomStringConvertible {
    public init(x: CGFloat, y: CGFloat) { cgPoint = CGPoint(x: x, y: y) }
    public init(normalizedPoint: CGPoint) { cgPoint = normalizedPoint }
    public init(imagePoint: CGPoint, in imageSize: CGSize) {
        let w = _vnD(imageSize.width), h = _vnD(imageSize.height)
        cgPoint = CGPoint(x: w > 0 ? _vnD(imagePoint.x) / w : 0, y: h > 0 ? _vnD(imagePoint.y) / h : 0)
    }
    public init(imagePoint: CGPoint, in imageSize: CGSize, normalizedTo regionOfInterest: NormalizedRect) {
        let n = NormalizedPoint(imagePoint: imagePoint, in: imageSize)
        let rw = _vnD(regionOfInterest.width), rh = _vnD(regionOfInterest.height)
        cgPoint = CGPoint(x: rw > 0 ? (_vnD(n.x) - _vnD(regionOfInterest.origin.x)) / rw : 0,
                          y: rh > 0 ? (_vnD(n.y) - _vnD(regionOfInterest.origin.y)) / rh : 0)
    }
    public static var zero: NormalizedPoint { NormalizedPoint(x: 0, y: 0) }
    public let cgPoint: CGPoint
    public var x: CGFloat { cgPoint.x }
    public var y: CGFloat { cgPoint.y }
    public func toImageCoordinates(from regionOfInterest: NormalizedRect, imageSize: CGSize, origin: CoordinateOrigin = .lowerLeft) -> CGPoint {
        let r = regionOfInterest
        let p = NormalizedPoint(x: CGFloat(_vnD(r.origin.x) + _vnD(x) * _vnD(r.width)),
                                y: CGFloat(_vnD(r.origin.y) + _vnD(y) * _vnD(r.height)))
        return p.toImageCoordinates(imageSize, origin: origin)
    }
    public func toImageCoordinates(_ imageSize: CGSize, origin: CoordinateOrigin = .lowerLeft) -> CGPoint {
        let ny: Double
        switch origin {
        case .lowerLeft: ny = _vnD(y)
        case .upperLeft: ny = 1 - _vnD(y)
        }
        return CGPoint(x: _vnD(x) * _vnD(imageSize.width), y: ny * _vnD(imageSize.height))
    }
    public func verticallyFlipped() -> NormalizedPoint { NormalizedPoint(x: x, y: CGFloat(1 - _vnD(y))) }
    public var description: String { "NormalizedPoint(x: \(_vnD(x)), y: \(_vnD(y)))" }
}

public struct NormalizedRect : Equatable, Hashable, Codable, Sendable, CustomStringConvertible {
    public init(x: CGFloat, y: CGFloat, width: CGFloat, height: CGFloat) {
        cgRect = CGRect(x: x, y: y, width: width, height: height)
    }
    public init(imageRect: CGRect, in imageSize: CGSize) {
        let w = _vnD(imageSize.width), h = _vnD(imageSize.height)
        cgRect = CGRect(x: w > 0 ? _vnD(imageRect.origin.x) / w : 0, y: h > 0 ? _vnD(imageRect.origin.y) / h : 0,
                        width: w > 0 ? _vnD(imageRect.size.width) / w : 0, height: h > 0 ? _vnD(imageRect.size.height) / h : 0)
    }
    public init(imageRect: CGRect, in imageSize: CGSize, normalizedTo regionOfInterest: NormalizedRect) {
        let n = NormalizedRect(imageRect: imageRect, in: imageSize)
        let rw = _vnD(regionOfInterest.width), rh = _vnD(regionOfInterest.height)
        let ox = _vnD(regionOfInterest.origin.x), oy = _vnD(regionOfInterest.origin.y)
        cgRect = CGRect(x: rw > 0 ? (_vnD(n.origin.x) - ox) / rw : 0, y: rh > 0 ? (_vnD(n.origin.y) - oy) / rh : 0,
                        width: rw > 0 ? _vnD(n.width) / rw : 0, height: rh > 0 ? _vnD(n.height) / rh : 0)
    }
    public init(normalizedRect: CGRect) { cgRect = normalizedRect }
    public static var fullImage: NormalizedRect { NormalizedRect(x: 0, y: 0, width: 1, height: 1) }
    public let cgRect: CGRect
    public var origin: CGPoint { cgRect.origin }
    public var width: CGFloat { cgRect.size.width }
    public var height: CGFloat { cgRect.size.height }
    public func toImageCoordinates(_ imageSize: CGSize, origin: CoordinateOrigin = .lowerLeft) -> CGRect {
        let iw = _vnD(imageSize.width), ih = _vnD(imageSize.height)
        let x = _vnD(cgRect.origin.x), y = _vnD(cgRect.origin.y), w = _vnD(width), h = _vnD(height)
        switch origin {
        case .lowerLeft: return CGRect(x: x * iw, y: y * ih, width: w * iw, height: h * ih)
        case .upperLeft: return CGRect(x: x * iw, y: (1 - y - h) * ih, width: w * iw, height: h * ih)
        }
    }
    public func toImageCoordinates(from regionOfInterest: NormalizedRect, imageSize: CGSize, origin: CoordinateOrigin = .lowerLeft) -> CGRect {
        let r = regionOfInterest
        let n = NormalizedRect(x: CGFloat(_vnD(r.origin.x) + _vnD(cgRect.origin.x) * _vnD(r.width)),
                               y: CGFloat(_vnD(r.origin.y) + _vnD(cgRect.origin.y) * _vnD(r.height)),
                               width: CGFloat(_vnD(width) * _vnD(r.width)), height: CGFloat(_vnD(height) * _vnD(r.height)))
        return n.toImageCoordinates(imageSize, origin: origin)
    }
    public func verticallyFlipped() -> NormalizedRect {
        NormalizedRect(x: cgRect.origin.x, y: CGFloat(1 - _vnD(cgRect.origin.y) - _vnD(height)), width: width, height: height)
    }
    public var description: String {
        "NormalizedRect(x: \(_vnD(cgRect.origin.x)), y: \(_vnD(cgRect.origin.y)), width: \(_vnD(width)), height: \(_vnD(height)))"
    }
}

/// menor retângulo normalizado que contém os pontos
internal func _vnCaixa(_ pts: [NormalizedPoint]) -> NormalizedRect {
    guard let p0 = pts.first else { return NormalizedRect(x: 0, y: 0, width: 0, height: 0) }
    var x0 = _vnD(p0.x), x1 = x0, y0 = _vnD(p0.y), y1 = y0
    for p in pts {
        x0 = min(x0, _vnD(p.x)); x1 = max(x1, _vnD(p.x)); y0 = min(y0, _vnD(p.y)); y1 = max(y1, _vnD(p.y))
    }
    return NormalizedRect(x: CGFloat(x0), y: CGFloat(y0), width: CGFloat(x1 - x0), height: CGFloat(y1 - y0))
}

public struct NormalizedCircle {
    public init(center: NormalizedPoint, radius: CGFloat) { self.center = center; self.radius = radius }
    public let center: NormalizedPoint
    public let radius: CGFloat
    public func contains(_ point: NormalizedPoint) -> Bool { _vnDist(point, center) <= _vnD(radius) }
    public func contains(_ point: NormalizedPoint, inCircumferentialRingOfWidth ringWidth: CGFloat) -> Bool {
        abs(_vnDist(point, center) - _vnD(radius)) <= _vnD(ringWidth) / 2
    }
    public static var zero: NormalizedCircle { NormalizedCircle(center: .zero, radius: 0) }
    /// menor círculo que contém os pontos (algoritmo incremental de Welzl, sem recursão)
    public static func boundingCircle(for points: [NormalizedPoint]) -> NormalizedCircle {
        let p = points.map { (_vnD($0.x), _vnD($0.y)) }
        guard !p.isEmpty else { return .zero }
        func dois(_ a: (Double, Double), _ b: (Double, Double)) -> (Double, Double, Double) {
            let cx = (a.0 + b.0) / 2, cy = (a.1 + b.1) / 2
            return (cx, cy, ((a.0 - cx) * (a.0 - cx) + (a.1 - cy) * (a.1 - cy)).squareRoot())
        }
        func tres(_ a: (Double, Double), _ b: (Double, Double), _ c: (Double, Double)) -> (Double, Double, Double) {
            let d = 2 * (a.0 * (b.1 - c.1) + b.0 * (c.1 - a.1) + c.0 * (a.1 - b.1))
            if abs(d) < 1e-12 {                                     // colineares: o maior dos três pares
                let x = [dois(a, b), dois(a, c), dois(b, c)]
                return x.max { $0.2 < $1.2 }!
            }
            let a2 = a.0 * a.0 + a.1 * a.1, b2 = b.0 * b.0 + b.1 * b.1, c2 = c.0 * c.0 + c.1 * c.1
            let ux = (a2 * (b.1 - c.1) + b2 * (c.1 - a.1) + c2 * (a.1 - b.1)) / d
            let uy = (a2 * (c.0 - b.0) + b2 * (a.0 - c.0) + c2 * (b.0 - a.0)) / d
            return (ux, uy, ((a.0 - ux) * (a.0 - ux) + (a.1 - uy) * (a.1 - uy)).squareRoot())
        }
        func dentro(_ c: (Double, Double, Double), _ q: (Double, Double)) -> Bool {
            ((q.0 - c.0) * (q.0 - c.0) + (q.1 - c.1) * (q.1 - c.1)).squareRoot() <= c.2 + 1e-9
        }
        var c = (p[0].0, p[0].1, 0.0)
        if p.count > 1 {
            for i in 1..<p.count {
                if dentro(c, p[i]) { continue }
                c = (p[i].0, p[i].1, 0)
                for j in 0..<i {
                    if dentro(c, p[j]) { continue }
                    c = dois(p[i], p[j])
                    for k in 0..<j where !dentro(c, p[k]) { c = tres(p[i], p[j], p[k]) }
                }
            }
        }
        return NormalizedCircle(center: NormalizedPoint(x: CGFloat(c.0), y: CGFloat(c.1)), radius: CGFloat(c.2))
    }
}
internal func _vnDist(_ a: NormalizedPoint, _ b: NormalizedPoint) -> Double {
    let dx = _vnD(a.x) - _vnD(b.x), dy = _vnD(a.y) - _vnD(b.y)
    return (dx * dx + dy * dy).squareRoot()
}

extension CGPoint {
    public var formattedDescription: String { "(\(_vnD(x)), \(_vnD(y)))" }
}
extension CGSize {
    public var formattedDescription: String { "(\(_vnD(width)) x \(_vnD(height)))" }
}
extension CGRect {
    public var formattedDescription: String {
        "(\(_vnD(origin.x)), \(_vnD(origin.y)), \(_vnD(size.width)), \(_vnD(size.height)))"
    }
}

// ---------------------------------------------------------------- enums simples

public enum ComputeStage : Codable, Equatable, Hashable, Sendable {
    case main
    case postProcessing
}

public enum ImageCropAndScaleAction : CaseIterable, Codable, Equatable, Hashable, Sendable {
    case centerCrop
    case scaleToFit
    case scaleToFill
    case scaleToFitPlus90CCWRotation
    case scaleToFillPlus90CCWRotation
    /// VNImageCropAndScaleOption
    internal var _vn: UInt {
        switch self {
        case .centerCrop: return 0
        case .scaleToFit: return 1
        case .scaleToFill: return 2
        case .scaleToFitPlus90CCWRotation: return 0x101
        case .scaleToFillPlus90CCWRotation: return 0x102
        }
    }
}

public enum Chirality : Codable, Equatable, Hashable, Sendable {
    case left
    case right
}

public enum ElementType : Codable, Equatable, Hashable, Sendable {
    case float
    case double
}

public enum BarcodeSymbology : CaseIterable, Codable, Equatable, Hashable, Sendable {
    case aztec
    case code39
    case code39Checksum
    case code39FullASCII
    case code39FullASCIIChecksum
    case code93
    case code93i
    case code128
    case dataMatrix
    case ean8
    case ean13
    case i2of5
    case i2of5Checksum
    case itf14
    case pdf417
    case qr
    case upce
    case codabar
    case gs1DataBar
    case gs1DataBarExpanded
    case gs1DataBarLimited
    case microPDF417
    case microQR
    case msiPlessey
    /// o sufixo da constante VNBarcodeSymbology* (o valor da string é o próprio nome da constante, como no macOS)
    internal var _sufixo: String {
        switch self {
        case .aztec: return "Aztec"
        case .code39: return "Code39"
        case .code39Checksum: return "Code39Checksum"
        case .code39FullASCII: return "Code39FullASCII"
        case .code39FullASCIIChecksum: return "Code39FullASCIIChecksum"
        case .code93: return "Code93"
        case .code93i: return "Code93i"
        case .code128: return "Code128"
        case .dataMatrix: return "DataMatrix"
        case .ean8: return "EAN8"
        case .ean13: return "EAN13"
        case .i2of5: return "I2of5"
        case .i2of5Checksum: return "I2of5Checksum"
        case .itf14: return "ITF14"
        case .pdf417: return "PDF417"
        case .qr: return "QR"
        case .upce: return "UPCE"
        case .codabar: return "Codabar"
        case .gs1DataBar: return "GS1DataBar"
        case .gs1DataBarExpanded: return "GS1DataBarExpanded"
        case .gs1DataBarLimited: return "GS1DataBarLimited"
        case .microPDF417: return "MicroPDF417"
        case .microQR: return "MicroQR"
        case .msiPlessey: return "MSIPlessey"
        }
    }
    internal var _vnNome: String { "VNBarcodeSymbology" + _sufixo }
    internal init?(_vnNome nome: String) {
        guard let s = BarcodeSymbology.allCases.first(where: { $0._vnNome == nome }) else { return nil }
        self = s
    }
}

// ---------------------------------------------------------------- VisionError

public enum VisionError : Error {
    case dataUnavailable(String)
    case internalError(String)
    case invalidArgument(String)
    case invalidFormat(String)
    case invalidImage(String)
    case invalidModel(String)
    case invalidOperation(String)
    case ioError(String)
    case operationFailed(String)
    case outOfBoundsError(String)
    case outOfMemory(String)
    case pixelBufferCreationFailed(CVReturn)
    case requestCancelled(String)
    case timeout(String)
    case timeStampNotFound(String)
    case unsupportedComputeDevice(String)
    case unsupportedComputeStage(String)
    case unsupportedRequest(String)
    case unsupportedRevision(String)
}
extension VisionError : LocalizedError {
    public var errorDescription: String? { description }
}
extension VisionError {
    public var description: String {
        switch self {
        case .dataUnavailable(let m): return "Data unavailable: \(m)"
        case .internalError(let m): return "Internal error: \(m)"
        case .invalidArgument(let m): return "Invalid argument: \(m)"
        case .invalidFormat(let m): return "Invalid format: \(m)"
        case .invalidImage(let m): return "Invalid image: \(m)"
        case .invalidModel(let m): return "Invalid model: \(m)"
        case .invalidOperation(let m): return "Invalid operation: \(m)"
        case .ioError(let m): return "I/O error: \(m)"
        case .operationFailed(let m): return "Operation failed: \(m)"
        case .outOfBoundsError(let m): return "Out of bounds: \(m)"
        case .outOfMemory(let m): return "Out of memory: \(m)"
        case .pixelBufferCreationFailed(let r): return "Pixel buffer creation failed: CVReturn \(r)"
        case .requestCancelled(let m): return "Request cancelled: \(m)"
        case .timeout(let m): return "Timeout: \(m)"
        case .timeStampNotFound(let m): return "Timestamp not found: \(m)"
        case .unsupportedComputeDevice(let m): return "Unsupported compute device: \(m)"
        case .unsupportedComputeStage(let m): return "Unsupported compute stage: \(m)"
        case .unsupportedRequest(let m): return "Unsupported request: \(m)"
        case .unsupportedRevision(let m): return "Unsupported revision: \(m)"
        }
    }
}

// ---------------------------------------------------------------- Joint e Joint3D

public struct Joint : Codable, Equatable, Hashable, Sendable, CustomStringConvertible {
    public let location: NormalizedPoint
    public let jointName: String
    public let confidence: Float
    internal init(location: NormalizedPoint, jointName: String, confidence: Float) {
        self.location = location; self.jointName = jointName; self.confidence = confidence
    }
    internal init(_ p: VNRecognizedPoint, nome: String) {
        self.init(location: NormalizedPoint(normalizedPoint: p.location), jointName: nome, confidence: p.confidence)
    }
    public func distance(to joint: Joint) -> CGFloat { CGFloat(_vnDist(location, joint.location)) }
    public var description: String { "Joint(\(jointName), location: \(location), confidence: \(confidence))" }
}

public struct Joint3D : Codable, Equatable, Hashable, Sendable {
    internal let _posicao: _VNMatriz4
    internal let _local: _VNMatriz4
    public var position: simd_float4x4 { _posicao.m }
    public var localPosition: simd_float4x4 { _local.m }
    public let identifier: String
    public let parentJoint: String
    public init(position: simd_float4x4, localPosition: simd_float4x4, identifer: String, parentJoint: String) {
        _posicao = _VNMatriz4(position); _local = _VNMatriz4(localPosition)
        identifier = identifer; self.parentJoint = parentJoint
    }
}
