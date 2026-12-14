// mOS — overlay Swift do Cinematic (onda 13): a sessão de renderização (o desfoque de profundidade de campo a partir do
// mapa de disparidade) e o rastreador de objeto.
//
// O renderizador roda na CPU, no momento da chamada, e devolve o quadro pronto antes do commit do command buffer (o
// trabalho já terminou quando o buffer completa). O raio do círculo de confusão de cada pixel cresce com a distância
// entre a disparidade do pixel e a de foco e cai com o f-number: |Δd| × 1% da largura × (2,8 / f), até 2% da largura;
// o desfoque é a média de uma caixa daquele raio (tabela de somas). Pixels sem disparidade válida ficam nítidos.
// Formatos: os de sourcePixelFormatTypes/destinationPixelFormatTypes (os mesmos do macOS 27.2, medidos no host);
// texturas de destino em rgba16Float, rgba8Unorm, bgra8Unorm (RGBA) e r8/rg8 ou r16/rg16Unorm (luma e croma).
//
// O rastreador não tem modelo: findObject cresce a região de luminância parecida em volta do ponto (nada para uma
// imagem lisa, como no macOS); o rastreio procura, perto do último retângulo, o trecho de luminância e disparidade mais
// parecido com o do início, e perde o objeto (nil) quando o trecho não tem textura ou a semelhança cai.
import AVFoundation
import CoreMedia
import CoreVideo
import Foundation
import Metal

internal let _cnF420v: OSType = 0x3432_3076
internal let _cnF422v: OSType = 0x3432_3276
internal let _cnFx420: OSType = 0x7834_3230
internal let _cnFx422: OSType = 0x7834_3232
internal let _cnFRGhA: OSType = 0x5247_6841
internal let _cnFBGRA: OSType = 0x4247_5241
internal let _cnFRGBA: OSType = 0x5247_4241
internal let _cnFARGB: OSType = 0x0000_0020

// um plano de amostras em [0, 1], com 1 ou 2 componentes intercalados
internal struct _CNPlano {
    var w: Int
    var h: Int
    var c: Int
    var v: [Float]

    init(w: Int, h: Int, c: Int) {
        self.w = w
        self.h = h
        self.c = c
        v = [Float](repeating: 0, count: w * h * c)
    }

    // amostra pelo vizinho mais próximo em coordenadas de outro tamanho
    func amostra(_ x: Int, _ y: Int, _ ow: Int, _ oh: Int, _ k: Int) -> Float {
        let sx = min(x * w / max(ow, 1), w - 1), sy = min(y * h / max(oh, 1), h - 1)
        return v[(sy * w + sx) * c + k]
    }
}

internal func _cnDezBits(_ f: OSType) -> Bool {
    return f == _cnFx420 || f == _cnFx422
}

internal func _cnYUV(_ f: OSType) -> Bool {
    return f == _cnF420v || f == _cnF422v || f == _cnFx420 || f == _cnFx422
}

// lê os dois planos de um buffer YUV biplanar (8 bits ou 10 bits nos bits altos de 16)
internal func _cnLerYUV(_ b: CVPixelBuffer) -> (_CNPlano, _CNPlano)? {
    let f = CVPixelBufferGetPixelFormatType(b)
    guard _cnYUV(f), CVPixelBufferGetPlaneCount(b) >= 2, _cnTravar(b, true) else {
        return nil
    }
    defer { _cnDestravar(b, true) }
    let dez = _cnDezBits(f)
    var planos: [_CNPlano] = []
    for p in 0..<2 {
        let w = CVPixelBufferGetWidthOfPlane(b, p), h = CVPixelBufferGetHeightOfPlane(b, p)
        guard w > 0, h > 0, let base = CVPixelBufferGetBaseAddressOfPlane(b, p) else {
            return nil
        }
        let bpr = CVPixelBufferGetBytesPerRowOfPlane(b, p)
        var pl = _CNPlano(w: w, h: h, c: p == 0 ? 1 : 2)
        for y in 0..<h {
            let lin = base.advanced(by: y * bpr)
            for i in 0..<(w * pl.c) {
                pl.v[y * w * pl.c + i] = dez
                    ? Float(lin.load(fromByteOffset: i * 2, as: UInt16.self) >> 6) / 1023
                    : Float(lin.load(fromByteOffset: i, as: UInt8.self)) / 255
            }
        }
        planos.append(pl)
    }
    return (planos[0], planos[1])
}

internal func _cnEscreverYUV(_ b: CVPixelBuffer, _ luma: _CNPlano, _ croma: _CNPlano) -> Bool {
    let f = CVPixelBufferGetPixelFormatType(b)
    guard _cnYUV(f), CVPixelBufferGetPlaneCount(b) >= 2, _cnTravar(b, false) else {
        return false
    }
    defer { _cnDestravar(b, false) }
    let dez = _cnDezBits(f)
    for p in 0..<2 {
        let src = p == 0 ? luma : croma
        let w = CVPixelBufferGetWidthOfPlane(b, p), h = CVPixelBufferGetHeightOfPlane(b, p)
        guard let base = CVPixelBufferGetBaseAddressOfPlane(b, p) else {
            return false
        }
        let bpr = CVPixelBufferGetBytesPerRowOfPlane(b, p)
        for y in 0..<h {
            let lin = base.advanced(by: y * bpr)
            for x in 0..<w {
                for k in 0..<src.c {
                    let v = min(max(src.amostra(x, y, w, h, k), 0), 1)
                    let i = x * src.c + k
                    if dez {
                        lin.storeBytes(of: UInt16((v * 1023).rounded()) << 6, toByteOffset: i * 2, as: UInt16.self)
                    } else {
                        lin.storeBytes(of: UInt8((v * 255).rounded()), toByteOffset: i, as: UInt8.self)
                    }
                }
            }
        }
    }
    return true
}

// YCbCr de faixa de vídeo (BT.709) para RGB linear de tela em [0, 1]
internal func _cnRGB(_ luma: _CNPlano, _ croma: _CNPlano, _ x: Int, _ y: Int, _ w: Int, _ h: Int) -> (Float, Float, Float) {
    let yy = (luma.amostra(x, y, w, h, 0) - 16.0 / 255) * (255.0 / 219)
    let cb = (croma.amostra(x, y, w, h, 0) - 128.0 / 255) * (255.0 / 224)
    let cr = (croma.amostra(x, y, w, h, 1) - 128.0 / 255) * (255.0 / 224)
    let r = yy + 1.5748 * cr
    let g = yy - 0.1873 * cb - 0.4681 * cr
    let bl = yy + 1.8556 * cb
    return (min(max(r, 0), 1), min(max(g, 0), 1), min(max(bl, 0), 1))
}

internal func _cnEscreverRGhA(_ b: CVPixelBuffer, _ luma: _CNPlano, _ croma: _CNPlano) -> Bool {
    guard CVPixelBufferGetPixelFormatType(b) == _cnFRGhA, _cnTravar(b, false) else {
        return false
    }
    defer { _cnDestravar(b, false) }
    let w = CVPixelBufferGetWidth(b), h = CVPixelBufferGetHeight(b)
    guard let base = CVPixelBufferGetBaseAddress(b) else {
        return false
    }
    let bpr = CVPixelBufferGetBytesPerRow(b)
    for y in 0..<h {
        let lin = base.advanced(by: y * bpr)
        for x in 0..<w {
            let (r, g, bl) = _cnRGB(luma, croma, x, y, w, h)
            for (k, v) in [r, g, bl, 1].enumerated() {
                lin.storeBytes(of: _cnFloatParaMeio(v), toByteOffset: (x * 4 + k) * 2, as: UInt16.self)
            }
        }
    }
    return true
}

// mapa de disparidade inteiro (NaN onde não há valor válido)
internal func _cnMapaDisparidade(_ b: CVPixelBuffer) -> _CNPlano? {
    let f = CVPixelBufferGetPixelFormatType(b)
    let meio = f == _cnFormatoDisparidade16 || f == _cnFormatoProfundidade16
    let prof = f == _cnFormatoProfundidade16 || f == _cnFormatoProfundidade32
    guard meio || f == _cnFormatoDisparidade32 || f == _cnFormatoProfundidade32, _cnTravar(b, true) else {
        return nil
    }
    defer { _cnDestravar(b, true) }
    let w = CVPixelBufferGetWidth(b), h = CVPixelBufferGetHeight(b)
    guard w > 0, h > 0, let base = CVPixelBufferGetBaseAddress(b) else {
        return nil
    }
    let bpr = CVPixelBufferGetBytesPerRow(b)
    var m = _CNPlano(w: w, h: h, c: 1)
    for y in 0..<h {
        let lin = base.advanced(by: y * bpr)
        for x in 0..<w {
            var v = meio ? _cnMeioParaFloat(lin.load(fromByteOffset: x * 2, as: UInt16.self))
                : lin.load(fromByteOffset: x * 4, as: Float.self)
            if prof {
                v = v > 0 ? 1 / v : .nan
            }
            m.v[y * w + x] = v.isFinite ? v : .nan
        }
    }
    return m
}

// média numa caixa de raio variável (raio por pixel no tamanho do plano)
internal func _cnDesfocar(_ p: _CNPlano, _ raio: (Int, Int) -> Int) -> _CNPlano {
    let w = p.w, h = p.h, c = p.c
    var soma = [Double](repeating: 0, count: (w + 1) * (h + 1) * c)
    for y in 0..<h {
        var linha = [Double](repeating: 0, count: c)
        for x in 0..<w {
            for k in 0..<c {
                linha[k] += Double(p.v[(y * w + x) * c + k])
                soma[((y + 1) * (w + 1) + x + 1) * c + k] = soma[(y * (w + 1) + x + 1) * c + k] + linha[k]
            }
        }
    }
    var saida = p
    for y in 0..<h {
        for x in 0..<w {
            let r = raio(x, y)
            if r <= 0 {
                continue
            }
            let x0 = max(x - r, 0), x1 = min(x + r, w - 1), y0 = max(y - r, 0), y1 = min(y + r, h - 1)
            let n = Double((x1 - x0 + 1) * (y1 - y0 + 1))
            for k in 0..<c {
                let a = soma[((y1 + 1) * (w + 1) + x1 + 1) * c + k] - soma[(y0 * (w + 1) + x1 + 1) * c + k]
                    - soma[((y1 + 1) * (w + 1) + x0) * c + k] + soma[(y0 * (w + 1) + x0) * c + k]
                saida.v[(y * w + x) * c + k] = Float(a / n)
            }
        }
    }
    return saida
}

internal func _cnPixelBuffer(_ b: CVReadOnlyPixelBuffer) -> CVPixelBuffer {
    return b.withUnsafeBuffer { $0 }
}

// MARK: - sessão de renderização

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNRenderingSession {
    public struct Attributes {
        public let renderingVersion: Int

        // a versão de renderização do original: 1 (CNCinematicResourceVersion1) num ativo cinemático; 0, sem erro,
        // num ativo que não é (medido no macOS 27.2)
        public init(asset: AVAsset) async throws {
            renderingVersion = _cnReconhecer(asset) != nil ? CNCinematicResourceVersion.version1.rawValue : 0
        }
    }

    public struct FrameAttributes {
        public var focusDisparity: Float
        public var fNumber: Float

        internal init(focusDisparity: Float, fNumber: Float) {
            self.focusDisparity = focusDisparity
            self.fNumber = fNumber
        }

        // amostra de metadados em caixas (QuickTime 'mebx'): [tamanho u32 BE][ID local u32 BE][valor]; o ID local n é
        // o n-ésimo identificador do format description. Os valores de disparidade de foco e de f-number são float
        // big-endian de 32 ou 64 bits. Sem os dois (ou numa sessão de ativo não cinemático), nil.
        public init?(sampleBuffer: CMSampleBuffer, sessionAttributes: CNRenderingSession.Attributes) {
            guard sessionAttributes.renderingVersion > 0, let fd = CMSampleBufferGetFormatDescription(sampleBuffer),
                  let ids = CMMetadataFormatDescriptionGetIdentifiers(fd),
                  let bloco = CMSampleBufferGetDataBuffer(sampleBuffer) else {
                return nil
            }
            let nomes = [AnyObject]._unconditionallyBridgeFromObjectiveC(unsafeBitCast(ids, to: NSArray.self)).map {
                _cnTexto($0 as? NSString).lowercased()
            }
            let n = CMBlockBufferGetDataLength(bloco)
            var bytes = [UInt8](repeating: 0, count: n)
            guard n >= 8, CMBlockBufferCopyDataBytes(bloco, 0, n, &bytes) == noErr else {
                return nil
            }
            var foco: Float?, abertura: Float?
            var pos = 0
            func be32(_ i: Int) -> UInt32 {
                return UInt32(bytes[i]) << 24 | UInt32(bytes[i + 1]) << 16 | UInt32(bytes[i + 2]) << 8 | UInt32(bytes[i + 3])
            }
            while pos + 8 <= n {
                let tam = Int(be32(pos)), id = Int(be32(pos + 4))
                guard tam >= 8, pos + tam <= n else {
                    break
                }
                var valor: Float?
                if tam - 8 == 4 {
                    valor = Float(bitPattern: be32(pos + 8))
                } else if tam - 8 == 8 {
                    valor = Float(Double(bitPattern: UInt64(be32(pos + 8)) << 32 | UInt64(be32(pos + 12))))
                }
                if let v = valor, id >= 1, id <= nomes.count {
                    let nome = nomes[id - 1]
                    if nome.contains("disparity") {
                        foco = v
                    } else if nome.contains("fnumber") || nome.contains("f-number") || nome.contains("aperture") {
                        abertura = v
                    }
                }
                pos += tam
            }
            guard let f = foco, let a = abertura else {
                return nil
            }
            self.init(focusDisparity: f, fNumber: a)
        }

        // o mesmo, a partir dos itens do grupo (valor numérico, identificador com disparidade e f-number)
        public init?(timedMetadataGroup metadataGroup: AVTimedMetadataGroup, sessionAttributes: CNRenderingSession.Attributes) {
            guard sessionAttributes.renderingVersion > 0 else {
                return nil
            }
            var foco: Float?, abertura: Float?
            for item in _cnLista(metadataGroup.items as NSArray, AVMetadataItem.self) {
                let nome = _cnTexto(item.identifier.map { $0 as NSString }).lowercased()
                guard let v = item.numberValue?.floatValue else {
                    continue
                }
                if nome.contains("disparity") {
                    foco = v
                } else if nome.contains("fnumber") || nome.contains("f-number") || nome.contains("aperture") {
                    abertura = v
                }
            }
            guard let f = foco, let a = abertura else {
                return nil
            }
            self.init(focusDisparity: f, fNumber: a)
        }
    }

    final public let commandQueue: any MTLCommandQueue
    final public let sessionAttributes: CNRenderingSession.Attributes
    final public let preferredTransform: CGAffineTransform
    final public let quality: CNRenderingQuality

    public init(commandQueue: any MTLCommandQueue, sessionAttributes: CNRenderingSession.Attributes,
                preferredTransform: CGAffineTransform, quality: CNRenderingQuality) {
        self.commandQueue = commandQueue
        self.sessionAttributes = sessionAttributes
        self.preferredTransform = preferredTransform
        self.quality = quality
    }

    public static var sourcePixelFormatTypes: [OSType] {
        return [_cnFx422, _cnFx420, _cnF422v, _cnF420v, _cnFormatoDisparidade16]
    }

    public static var destinationPixelFormatTypes: [OSType] {
        return [_cnFx422, _cnFx420, _cnF422v, _cnF420v, _cnFRGhA]
    }

    // o quadro desfocado (luma e croma no tamanho da origem)
    internal func _render(_ fa: FrameAttributes, _ img: CVPixelBuffer, _ disp: CVPixelBuffer?) -> (_CNPlano, _CNPlano)? {
        guard let (luma, croma) = _cnLerYUV(img) else {
            return nil
        }
        guard let d = disp.flatMap(_cnMapaDisparidade) else {
            return (luma, croma)
        }
        let w = luma.w
        let ganho = Float(w) * 0.01 * (2.8 / max(fa.fNumber, 0.5))
        let teto = Float(w) * 0.02
        let foco = fa.focusDisparity
        func raio(_ x: Int, _ y: Int, _ pw: Int, _ ph: Int) -> Int {
            let v = d.amostra(x, y, pw, ph, 0)
            guard v.isFinite, foco.isFinite else {
                return 0
            }
            // o raio é medido na luma; num plano menor (croma) ele encolhe na mesma proporção
            let r = min(abs(v - foco) * ganho, teto) * Float(pw) / Float(w)
            return Int(r.rounded())
        }
        let l2 = _cnDesfocar(luma) { raio($0, $1, luma.w, luma.h) }
        let c2 = _cnDesfocar(croma) { raio($0, $1, croma.w, croma.h) }
        return (l2, c2)
    }

    internal func _texturaRGBA(_ t: any MTLTexture, _ luma: _CNPlano, _ croma: _CNPlano) -> Bool {
        let w = t.width, h = t.height
        let fmt = t.pixelFormat
        guard w > 0, h > 0 else {
            return false
        }
        switch fmt {
        case .rgba16Float:
            var px = [UInt16](repeating: 0, count: w * h * 4)
            for y in 0..<h {
                for x in 0..<w {
                    let (r, g, b) = _cnRGB(luma, croma, x, y, w, h)
                    let i = (y * w + x) * 4
                    px[i] = _cnFloatParaMeio(r)
                    px[i + 1] = _cnFloatParaMeio(g)
                    px[i + 2] = _cnFloatParaMeio(b)
                    px[i + 3] = _cnFloatParaMeio(1)
                }
            }
            px.withUnsafeBytes {
                t.replace(MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0, withBytes: $0.baseAddress!, bytesPerRow: w * 8)
            }
        case .rgba8Unorm, .bgra8Unorm:
            var px = [UInt8](repeating: 0, count: w * h * 4)
            for y in 0..<h {
                for x in 0..<w {
                    let (r, g, b) = _cnRGB(luma, croma, x, y, w, h)
                    let i = (y * w + x) * 4
                    let rgb = fmt == .bgra8Unorm ? [b, g, r] : [r, g, b]
                    for k in 0..<3 {
                        px[i + k] = UInt8((rgb[k] * 255).rounded())
                    }
                    px[i + 3] = 255
                }
            }
            px.withUnsafeBytes {
                t.replace(MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0, withBytes: $0.baseAddress!, bytesPerRow: w * 4)
            }
        default:
            return false
        }
        return true
    }

    // um plano numa textura de 1 (luma) ou 2 (croma) componentes de 8 ou 16 bits
    internal func _texturaPlano(_ t: any MTLTexture, _ p: _CNPlano) -> Bool {
        let w = t.width, h = t.height
        let fmt = t.pixelFormat
        let comps: Int
        let dezesseis: Bool
        switch fmt {
        case .r8Unorm: comps = 1; dezesseis = false
        case .rg8Unorm: comps = 2; dezesseis = false
        case .r16Unorm: comps = 1; dezesseis = true
        case .rg16Unorm: comps = 2; dezesseis = true
        default: return false
        }
        guard comps == p.c, w > 0, h > 0 else {
            return false
        }
        if dezesseis {
            var px = [UInt16](repeating: 0, count: w * h * comps)
            for y in 0..<h {
                for x in 0..<w {
                    for k in 0..<comps {
                        px[(y * w + x) * comps + k] = UInt16((min(max(p.amostra(x, y, w, h, k), 0), 1) * 65535).rounded())
                    }
                }
            }
            px.withUnsafeBytes {
                t.replace(MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0, withBytes: $0.baseAddress!,
                          bytesPerRow: w * comps * 2)
            }
        } else {
            var px = [UInt8](repeating: 0, count: w * h * comps)
            for y in 0..<h {
                for x in 0..<w {
                    for k in 0..<comps {
                        px[(y * w + x) * comps + k] = UInt8((min(max(p.amostra(x, y, w, h, k), 0), 1) * 255).rounded())
                    }
                }
            }
            px.withUnsafeBytes {
                t.replace(MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0, withBytes: $0.baseAddress!,
                          bytesPerRow: w * comps)
            }
        }
        return true
    }

    internal func _destinoBuffer(_ fa: FrameAttributes, _ img: CVPixelBuffer, _ disp: CVPixelBuffer?,
                                 _ dst: CVPixelBuffer) -> Bool {
        guard let (l, c) = _render(fa, img, disp) else {
            return false
        }
        return CVPixelBufferGetPixelFormatType(dst) == _cnFRGhA ? _cnEscreverRGhA(dst, l, c) : _cnEscreverYUV(dst, l, c)
    }

    public func encodeRender(to commandBuffer: any MTLCommandBuffer, frameAttributes: CNRenderingSession.FrameAttributes,
                             sourceImage: CVPixelBuffer, sourceDisparity: CVPixelBuffer,
                             destinationImage: CVPixelBuffer) -> Bool {
        return _destinoBuffer(frameAttributes, sourceImage, sourceDisparity, destinationImage)
    }

    public func encodeRender(to commandBuffer: any MTLCommandBuffer, frameAttributes: CNRenderingSession.FrameAttributes,
                             sourceImage: CVPixelBuffer, sourceDisparity: CVPixelBuffer,
                             destinationRGBA: any MTLTexture) -> Bool {
        guard let (l, c) = _render(frameAttributes, sourceImage, sourceDisparity) else {
            return false
        }
        return _texturaRGBA(destinationRGBA, l, c)
    }

    public func encodeRender(to commandBuffer: any MTLCommandBuffer, frameAttributes: CNRenderingSession.FrameAttributes,
                             sourceImage: CVPixelBuffer, sourceDisparity: CVPixelBuffer,
                             destinationLuma: any MTLTexture, destinationChroma: any MTLTexture) -> Bool {
        guard let (l, c) = _render(frameAttributes, sourceImage, sourceDisparity) else {
            return false
        }
        return _texturaPlano(destinationLuma, l) && _texturaPlano(destinationChroma, c)
    }

    // sem disparidade, o quadro sai nítido (não há de onde tirar a profundidade)
    public func encodeRender(to commandBuffer: any MTLCommandBuffer, frameAttributes: CNRenderingSession.FrameAttributes,
                             sourceImage: CVReadOnlyPixelBuffer, sourceDisparity: CVReadOnlyPixelBuffer? = nil,
                             destinationImage: CVPixelBuffer) -> Bool {
        return _destinoBuffer(frameAttributes, _cnPixelBuffer(sourceImage), sourceDisparity.map(_cnPixelBuffer),
                              destinationImage)
    }

    public func encodeRender(to commandBuffer: any MTLCommandBuffer, frameAttributes: CNRenderingSession.FrameAttributes,
                             sourceImage: CVReadOnlyPixelBuffer, sourceDisparity: CVReadOnlyPixelBuffer? = nil,
                             destinationRGBA: any MTLTexture) -> Bool {
        guard let (l, c) = _render(frameAttributes, _cnPixelBuffer(sourceImage), sourceDisparity.map(_cnPixelBuffer)) else {
            return false
        }
        return _texturaRGBA(destinationRGBA, l, c)
    }

    public func encodeRender(to commandBuffer: any MTLCommandBuffer, frameAttributes: CNRenderingSession.FrameAttributes,
                             sourceImage: CVReadOnlyPixelBuffer, sourceDisparity: CVReadOnlyPixelBuffer? = nil,
                             destinationLuma: any MTLTexture, destinationChroma: any MTLTexture) -> Bool {
        guard let (l, c) = _render(frameAttributes, _cnPixelBuffer(sourceImage), sourceDisparity.map(_cnPixelBuffer)) else {
            return false
        }
        return _texturaPlano(destinationLuma, l) && _texturaPlano(destinationChroma, c)
    }
}

// MARK: - rastreador de objeto

// luminância em [0, 1] de um buffer YUV biplanar ou de 32 bits BGRA/RGBA/ARGB
internal func _cnLuma(_ b: CVPixelBuffer) -> _CNPlano? {
    if let (l, _) = _cnLerYUV(b) {
        return l
    }
    let f = CVPixelBufferGetPixelFormatType(b)
    guard f == _cnFBGRA || f == _cnFRGBA || f == _cnFARGB, _cnTravar(b, true) else {
        return nil
    }
    defer { _cnDestravar(b, true) }
    let w = CVPixelBufferGetWidth(b), h = CVPixelBufferGetHeight(b)
    guard w > 0, h > 0, let base = CVPixelBufferGetBaseAddress(b) else {
        return nil
    }
    let bpr = CVPixelBufferGetBytesPerRow(b)
    let (ir, ig, ib) = f == _cnFBGRA ? (2, 1, 0) : f == _cnFRGBA ? (0, 1, 2) : (1, 2, 3)
    var p = _CNPlano(w: w, h: h, c: 1)
    for y in 0..<h {
        let lin = base.advanced(by: y * bpr)
        for x in 0..<w {
            let r = Float(lin.load(fromByteOffset: x * 4 + ir, as: UInt8.self))
            let g = Float(lin.load(fromByteOffset: x * 4 + ig, as: UInt8.self))
            let bl = Float(lin.load(fromByteOffset: x * 4 + ib, as: UInt8.self))
            p.v[y * w + x] = (0.2126 * r + 0.7152 * g + 0.0722 * bl) / 255
        }
    }
    return p
}

// trecho de luminância amostrado numa grade fixa dentro do retângulo normalizado
internal let _cnLadoTrecho = 16

internal func _cnTrecho(_ p: _CNPlano, _ r: CGRect) -> [Float] {
    var t = [Float](repeating: 0, count: _cnLadoTrecho * _cnLadoTrecho)
    for j in 0..<_cnLadoTrecho {
        for i in 0..<_cnLadoTrecho {
            let nx = Double(r.minX) + (Double(i) + 0.5) / Double(_cnLadoTrecho) * Double(r.width)
            let ny = Double(r.minY) + (Double(j) + 0.5) / Double(_cnLadoTrecho) * Double(r.height)
            let x = min(max(Int(nx * Double(p.w)), 0), p.w - 1), y = min(max(Int(ny * Double(p.h)), 0), p.h - 1)
            t[j * _cnLadoTrecho + i] = p.v[y * p.w + x]
        }
    }
    return t
}

internal func _cnDesvio(_ t: [Float]) -> Float {
    let m = t.reduce(0, +) / Float(t.count)
    return (t.reduce(0) { $0 + ($1 - m) * ($1 - m) } / Float(t.count)).squareRoot()
}

// correlação normalizada entre dois trechos (1 = iguais na forma)
internal func _cnCorrelacao(_ a: [Float], _ b: [Float]) -> Float {
    let ma = a.reduce(0, +) / Float(a.count), mb = b.reduce(0, +) / Float(b.count)
    var s = Float(0), sa = Float(0), sb = Float(0)
    for i in a.indices {
        s += (a[i] - ma) * (b[i] - mb)
        sa += (a[i] - ma) * (a[i] - ma)
        sb += (b[i] - mb) * (b[i] - mb)
    }
    let d = (sa * sb).squareRoot()
    return d > 0 ? s / d : 0
}

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNObjectTracker {
    internal let _fila: any MTLCommandQueue
    internal var _molde: [Float] = []
    internal var _disparidade: Float = .nan
    internal var _ret: CGRect = .null
    internal var _deteccoes: [CNDetection] = []

    public static var isSupported: Bool {
        return true
    }

    public init(commandQueue: any MTLCommandQueue) {
        _fila = commandQueue
    }

    // a região conexa de luminância parecida (±8%) com a do ponto; nil se ela some ou toma quase a imagem toda
    public func findObject(at point: CGPoint, sourceImage: CVPixelBuffer) -> CNBoundsPrediction? {
        guard let p = _cnLuma(sourceImage) else {
            return nil
        }
        // a busca roda numa grade de no máximo 128 colunas
        let passo = max(1, p.w / 128)
        let gw = (p.w + passo - 1) / passo, gh = (p.h + passo - 1) / passo
        let sx = min(max(Int(Double(point.x) * Double(gw)), 0), gw - 1)
        let sy = min(max(Int(Double(point.y) * Double(gh)), 0), gh - 1)
        func lum(_ x: Int, _ y: Int) -> Float {
            return p.v[min(y * passo, p.h - 1) * p.w + min(x * passo, p.w - 1)]
        }
        let ref = lum(sx, sy)
        var visto = [Bool](repeating: false, count: gw * gh)
        var pilha = [(sx, sy)]
        visto[sy * gw + sx] = true
        var x0 = sx, x1 = sx, y0 = sy, y1 = sy, n = 0
        var dentro = Float(0)
        while let (x, y) = pilha.popLast() {
            n += 1
            dentro += lum(x, y)
            x0 = min(x0, x)
            x1 = max(x1, x)
            y0 = min(y0, y)
            y1 = max(y1, y)
            for (dx, dy) in [(1, 0), (-1, 0), (0, 1), (0, -1)] {
                let nx = x + dx, ny = y + dy
                guard nx >= 0, ny >= 0, nx < gw, ny < gh, !visto[ny * gw + nx], abs(lum(nx, ny) - ref) <= 0.08 else {
                    continue
                }
                visto[ny * gw + nx] = true
                pilha.append((nx, ny))
            }
        }
        let total = gw * gh
        guard n * 1000 >= total, n * 10 <= total * 6 else {
            return nil
        }
        // a confiança é o contraste entre a região e a moldura em volta dela
        var fora = Float(0), nf = 0
        for x in max(x0 - 1, 0)...min(x1 + 1, gw - 1) {
            for y in [y0 - 1, y1 + 1] where y >= 0 && y < gh {
                fora += lum(x, y)
                nf += 1
            }
        }
        let contraste = nf > 0 ? abs(dentro / Float(n) - fora / Float(nf)) : 0
        let r = CGRect(x: Double(x0) / Double(gw), y: Double(y0) / Double(gh),
                       width: Double(x1 - x0 + 1) / Double(gw), height: Double(y1 - y0 + 1) / Double(gh))
        return CNBoundsPrediction(normalizedBounds: r, confidence: min(contraste * 4, 1))
    }

    public func startTracking(at time: CMTime, within normalizedBounds: CGRect, sourceImage: CVPixelBuffer,
                              sourceDisparity: CVPixelBuffer) -> Bool {
        let r = normalizedBounds.standardized.intersection(CGRect(x: 0, y: 0, width: 1, height: 1))
        guard !r.isNull, r.width > 0, r.height > 0, let p = _cnLuma(sourceImage) else {
            return false
        }
        _molde = _cnTrecho(p, r)
        _ret = r
        _disparidade = CNDetection.disparity(in: r, sourceDisparity: sourceDisparity, detectionType: .unknown)
        _deteccoes = [CNDetection(time: time, detectionType: .unknown, normalizedRect: r, focusDisparity: _disparidade)]
        return true
    }

    public func continueTracking(at time: CMTime, sourceImage: CVPixelBuffer,
                                 sourceDisparity: CVPixelBuffer) -> CNBoundsPrediction? {
        guard !_ret.isNull, let p = _cnLuma(sourceImage), _cnDesvio(_molde) > 0.01 else {
            return nil
        }
        // busca em volta do último retângulo, em passos de 1/8 do tamanho, até meio retângulo de distância
        var melhor: (CGRect, Float)?
        let px = _ret.width / 8, py = _ret.height / 8
        for j in -4...4 {
            for i in -4...4 {
                var r = _ret.offsetBy(dx: CGFloat(i) * px, dy: CGFloat(j) * py)
                r.origin.x = min(max(r.origin.x, 0), 1 - r.width)
                r.origin.y = min(max(r.origin.y, 0), 1 - r.height)
                var s = _cnCorrelacao(_molde, _cnTrecho(p, r))
                let d = CNDetection.disparity(in: r, sourceDisparity: sourceDisparity, detectionType: .unknown,
                                              priorDisparity: _disparidade)
                if d.isFinite, _disparidade.isFinite, _disparidade > 0 {
                    s -= min(abs(d - _disparidade) / _disparidade, 1) * 0.25
                }
                if melhor == nil || s > melhor!.1 {
                    melhor = (r, s)
                }
            }
        }
        guard let (r, s) = melhor, s >= 0.5 else {
            return nil
        }
        _ret = r
        let d = CNDetection.disparity(in: r, sourceDisparity: sourceDisparity, detectionType: .unknown,
                                      priorDisparity: _disparidade)
        if d.isFinite {
            _disparidade = d
        }
        _deteccoes.append(CNDetection(time: time, detectionType: .unknown, normalizedRect: r, focusDisparity: _disparidade))
        return CNBoundsPrediction(normalizedBounds: r, confidence: min(max(s, 0), 1))
    }

    // as detecções do rastreio numa trilha do app (tipo unknown, discreta, como no macOS 27.2)
    public func finishDetectionTrack() -> CNDetectionTrack {
        let t = CNCustomDetectionTrack(detections: _deteccoes, smooth: false)
        t._tipo = .unknown
        return t
    }

    public func resetDetectionTrack() {
        _deteccoes.removeAll()
        _molde = []
        _ret = .null
        _disparidade = .nan
    }
}
