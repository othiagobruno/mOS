// mOS — overlay Swift do MediaIntelligence, onda 14: o VideoAnalyzer e os pedidos de destaques e de quadro-chave.
//
// O vídeo é decodificado pelo AVAssetReader do libSystem (avfaudio.c), com a luminância de cada quadro (plano 0 do
// '420v', ou a média de B, G e R num buffer BGRA). De cada quadro saem três medidas numa grade de até 64x36 pontos:
// o contraste (desvio da luminância), a nitidez (gradiente médio) e o movimento (diferença para o quadro anterior).
//  - KeyFrameAnalysisRequest: o instante do quadro com a maior nota de nitidez x contraste, fora do primeiro e do
//    último 5% do vídeo (onde ficam os fades), como o quadro representativo do vídeo.
//  - HighlightAnalysisRequest: o vídeo em janelas de 1 s; o nível de cada janela é o movimento e o contraste
//    normalizados pelo maior do vídeo (0...1), e os destaques são as janelas seguidas com nível >= 0,6.
// É uma heurística de imagem: o macOS usa um modelo treinado, que o mOS não tem. Um arquivo que não abre ou sem faixa
// de vídeo dá .failure(MediaIntelligenceError.mediaProcessing) no resultado do pedido, como no macOS.
import Foundation
import CoreMedia
import CoreVideo
import ObjectiveC

// ---------------------------------------------------------------- pedidos e resultados

final public class VideoAnalyzer : Sendable {
    public protocol Result : Sendable {
    }
    public protocol Request : Sendable {
        associatedtype Result : VideoAnalyzer.Result
    }

    public static let shared: VideoAnalyzer = VideoAnalyzer()
    private init() {}

    /// roda os pedidos sobre o vídeo, decodificando-o uma vez só; cada pedido tem o seu resultado ou o seu erro
    final nonisolated(nonsending) public func analyze<each T>(_ asset: MediaIntelligenceVideoAsset, for request: repeat each T)
        async throws -> (repeat Swift.Result<(each T).Result, any Error>) where repeat each T : VideoAnalyzer.Request
    {
        try Task.checkCancellation()
        let medidas: Swift.Result<_MIMedidas, any Error>
        if case .url(let u) = asset.kind, let m = _miMedir(u) { medidas = .success(m) }
        else { medidas = .failure(MediaIntelligenceError.mediaProcessing) }
        return (repeat _miResultado(each request, medidas))
    }
}

final public class HighlightAnalysisRequest : VideoAnalyzer.Request {
    public struct Result : VideoAnalyzer.Result {
        /// os trechos de destaque, em ordem
        public let highlights: [CMTimeRange]
        /// o nível de interesse de cada janela de 1 s (0...1)
        public let levels: [(timeRange: CMTimeRange, level: Float)]
    }
    public init() {}
}

final public class KeyFrameAnalysisRequest : VideoAnalyzer.Request {
    public struct Result : VideoAnalyzer.Result {
        /// o instante do quadro representativo
        public let timestamp: CMTime
    }
    public init() {}
}

/// o resultado de um pedido a partir das medidas do vídeo
private func _miResultado<R: VideoAnalyzer.Request>(_ r: R, _ m: Swift.Result<_MIMedidas, any Error>)
    -> Swift.Result<R.Result, any Error>
{
    let med: _MIMedidas
    switch m {
    case .failure(let e): return .failure(e)
    case .success(let x): med = x
    }
    if r is HighlightAnalysisRequest, let x = _miDestaques(med) as? R.Result { return .success(x) }
    if r is KeyFrameAnalysisRequest, let x = _miQuadroChave(med) as? R.Result { return .success(x) }
    // um pedido de fora do framework: o MediaIntelligence não sabe processá-lo
    return .failure(MediaIntelligenceError.mediaProcessing)
}

// ---------------------------------------------------------------- análise

/// as medidas de cada quadro decodificado
internal struct _MIMedidas: Sendable {
    struct Quadro: Sendable { var t: Double; var contraste: Double; var nitidez: Double; var movimento: Double }
    var quadros: [Quadro]
    var duracao: Double
    var escala: Int32
}

private func _miQuadroChave(_ m: _MIMedidas) -> KeyFrameAnalysisRequest.Result? {
    guard !m.quadros.isEmpty else { return nil }
    let ini = m.duracao * 0.05, fim = m.duracao * 0.95
    var cand = m.quadros.filter { $0.t >= ini && $0.t <= fim }
    if cand.isEmpty { cand = m.quadros }
    let melhor = cand.max { ($0.nitidez * $0.contraste) < ($1.nitidez * $1.contraste) }!
    return KeyFrameAnalysisRequest.Result(timestamp: CMTimeMakeWithSeconds(melhor.t, m.escala))
}

private func _miDestaques(_ m: _MIMedidas) -> HighlightAnalysisRequest.Result? {
    guard !m.quadros.isEmpty else { return nil }
    let n = max(1, Int(ceil(max(m.duracao, m.quadros.last!.t + 1e-3))))
    var mov = [Double](repeating: 0, count: n), con = [Double](repeating: 0, count: n), cnt = [Int](repeating: 0, count: n)
    for q in m.quadros {
        let i = min(n - 1, max(0, Int(q.t)))
        mov[i] += q.movimento; con[i] += q.contraste; cnt[i] += 1
    }
    for i in 0..<n where cnt[i] > 0 { mov[i] /= Double(cnt[i]); con[i] /= Double(cnt[i]) }
    let mm = mov.max() ?? 0, mc = con.max() ?? 0
    var niveis: [(timeRange: CMTimeRange, level: Float)] = []
    var destaques: [CMTimeRange] = []
    var abre: Int? = nil
    func faixa(_ a: Int, _ b: Int) -> CMTimeRange {
        let s = Double(a), e = min(Double(b), max(m.duracao, Double(b)))
        return CMTimeRangeMake(CMTimeMakeWithSeconds(s, m.escala), CMTimeMakeWithSeconds(e - s, m.escala))
    }
    for i in 0..<n {
        let nm = mm > 0 ? mov[i] / mm : 0, nc = mc > 0 ? con[i] / mc : 0
        let nivel = cnt[i] > 0 ? Float(0.6 * nm + 0.4 * nc) : 0
        niveis.append((timeRange: faixa(i, i + 1), level: nivel))
        if nivel >= 0.6 { if abre == nil { abre = i } }
        else if let a = abre { destaques.append(faixa(a, i)); abre = nil }
    }
    if let a = abre { destaques.append(faixa(a, n)) }
    return HighlightAnalysisRequest.Result(highlights: destaques, levels: niveis)
}

// ---------------------------------------------------------------- leitura do vídeo pelo AVFoundation do libSystem

@objc private protocol _MIClasse {
    @objc(alloc) func alloc() -> AnyObject
}
@objc private protocol _MIClasseAtivo {
    @objc(assetWithURL:) func ativo(url: NSURL) -> AnyObject?
}
@objc private protocol _MIAtivo {
    @objc(tracksWithMediaType:) func faixas(tipo: NSString) -> NSArray
    @objc(duration) var duracao: CMTime { get }
}
@objc private protocol _MILeitorInit {
    @objc(initWithAsset:error:) func iniciar(ativo: AnyObject) throws -> AnyObject
}
@objc private protocol _MILeitor {
    @objc(canAddOutput:) func podeAdicionar(_ o: AnyObject) -> Bool
    @objc(addOutput:) func adicionar(_ o: AnyObject)
    @objc(startReading) func comecar() -> Bool
    @objc(cancelReading) func cancelar()
}
@objc private protocol _MIClasseSaida {
    @objc(assetReaderTrackOutputWithTrack:outputSettings:) func saida(faixa: AnyObject, ajustes: NSDictionary?) -> AnyObject?
}
@objc private protocol _MISaida {
    @objc(copyNextSampleBuffer) func proximo() -> CMSampleBuffer?
}
@inline(__always) private func _miComo<P>(_ o: AnyObject, _: P.Type) -> P { unsafeBitCast(o, to: P.self) }

/// decodifica o vídeo e mede cada quadro; nil quando o arquivo não abre ou não tem faixa de vídeo
private func _miMedir(_ url: URL) -> _MIMedidas? {
    guard FileManager.default.fileExists(atPath: url.path),
          let cAtivo = objc_lookUpClass("AVAsset"), let cLeitor = objc_lookUpClass("AVAssetReader"),
          let cSaida = objc_lookUpClass("AVAssetReaderTrackOutput"),
          let ativo = _miComo(cAtivo as AnyObject, _MIClasseAtivo.self).ativo(url: url._bridgeToObjectiveC())
    else { return nil }
    let a = _miComo(ativo, _MIAtivo.self)
    let faixas = a.faixas(tipo: "vide")
    guard faixas.count > 0 else { return nil }
    let bruto = _miComo(cLeitor as AnyObject, _MIClasse.self).alloc()
    guard let leitorO = try? _miComo(bruto, _MILeitorInit.self).iniciar(ativo: ativo) else { return nil }
    let leitor = _miComo(leitorO, _MILeitor.self)
    let ajustes = NSMutableDictionary()
    ajustes.setObject(NSNumber(value: UInt32(0x3432_3076)), forKey: "PixelFormatType" as NSString)   // '420v'
    guard let saidaO = _miComo(cSaida as AnyObject, _MIClasseSaida.self).saida(faixa: faixas.object(at: 0) as AnyObject, ajustes: ajustes),
          leitor.podeAdicionar(saidaO) else { return nil }
    leitor.adicionar(saidaO)
    guard leitor.comecar() else { return nil }
    let saida = _miComo(saidaO, _MISaida.self)
    let dur = a.duracao
    var med = _MIMedidas(quadros: [], duracao: dur.isValid ? max(0, CMTimeGetSeconds(dur)) : 0,
                         escala: dur.isValid && dur.timescale > 0 ? dur.timescale : 600)
    var anterior: [Double] = []
    while let sb = saida.proximo() {
        if Task.isCancelled { leitor.cancelar(); break }
        let t = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sb))
        guard let img = CMSampleBufferGetImageBuffer(sb) else { continue }
        let pb: CVPixelBuffer = img
        guard let luma = _miLuma(pb) else { continue }
        var q = _MIMedidas.Quadro(t: t, contraste: 0, nitidez: 0, movimento: 0)
        let n = Double(luma.v.count)
        var soma = 0.0
        for x in luma.v { soma += x }
        let media = soma / n
        var dq = 0.0
        for x in luma.v { let d: Double = x - media; dq += d * d }
        q.contraste = (dq / n).squareRoot()
        var g = 0.0
        let lw = luma.w, lh = luma.h, lv = luma.v
        for y in 0..<lh {
            for x in 0..<lw {
                let i = y * lw + x
                let c: Double = lv[i]
                if x + 1 < lw { let d: Double = lv[i + 1] - c; g += abs(d) }
                if y + 1 < lh { let d: Double = lv[i + lw] - c; g += abs(d) }
            }
        }
        q.nitidez = g / n
        if anterior.count == luma.v.count {
            var d = 0.0
            for i in 0..<luma.v.count { d += abs(luma.v[i] - anterior[i]) }
            q.movimento = d / n
        }
        anterior = luma.v
        med.quadros.append(q)
    }
    if let u = med.quadros.last?.t, med.duracao <= 0 { med.duracao = u }
    return med.quadros.isEmpty ? nil : med
}

/// a luminância do quadro numa grade de até 64x36 pontos (0...255)
private func _miLuma(_ pb: CVPixelBuffer) -> (v: [Double], w: Int, h: Int)? {
    guard CVPixelBufferLockBaseAddress(pb, CVPixelBufferLockFlags.readOnly.rawValue) == kCVReturnSuccess else { return nil }
    defer { _ = CVPixelBufferUnlockBaseAddress(pb, CVPixelBufferLockFlags.readOnly.rawValue) }
    let planar = CVPixelBufferGetPlaneCount(pb) > 0
    let base = planar ? CVPixelBufferGetBaseAddressOfPlane(pb, 0) : CVPixelBufferGetBaseAddress(pb)
    guard let p = base?.assumingMemoryBound(to: UInt8.self) else { return nil }
    let W = planar ? CVPixelBufferGetWidthOfPlane(pb, 0) : CVPixelBufferGetWidth(pb)
    let H = planar ? CVPixelBufferGetHeightOfPlane(pb, 0) : CVPixelBufferGetHeight(pb)
    let bpr = planar ? CVPixelBufferGetBytesPerRowOfPlane(pb, 0) : CVPixelBufferGetBytesPerRow(pb)
    guard W > 0, H > 0 else { return nil }
    let w = min(64, W), h = min(36, H)
    var v = [Double](repeating: 0, count: w * h)
    for y in 0..<h {
        let sy = y * H / h
        for x in 0..<w {
            let sx = x * W / w
            if planar { v[y * w + x] = Double(p[sy * bpr + sx]) }
            else {
                let o = sy * bpr + sx * 4
                v[y * w + x] = (Double(p[o]) + Double(p[o + 1]) + Double(p[o + 2])) / 3
            }
        }
    }
    return (v, w, h)
}
