// mOS — VisionKit (onda 14): ImageAnalyzer e ImageAnalysis com os nomes da Apple. A análise roda o reconhecimento de
// texto (VNRecognizeTextRequest) e de códigos (VNDetectBarcodesRequest) do Vision do libSystem, pelo runtime ObjC: as
// classes VN* não são redeclaradas neste módulo (ver include/VisionKit_mos.h). O Visual Look Up depende de um serviço
// de rede da Apple que o mOS não tem: o tipo .visualLookUp é aceito e nunca traz resultado, como num Mac sem o serviço.
@_exported import VisionKit
import Foundation
import AppKit
import ObjectiveC

// ---------------------------------------------------------------- as classes ObjC do Vision e do CoreImage, por selector

@objc private protocol _VKPedidoTexto {
    @objc(recognitionLanguages) var recognitionLanguages: NSArray { get }
    @objc(setRecognitionLanguages:) func setRecognitionLanguages(_ l: NSArray)
    @objc(setUsesLanguageCorrection:) func setUsesLanguageCorrection(_ b: Bool)
    @objc(setRecognitionLevel:) func setRecognitionLevel(_ n: Int)
    @objc(supportedRecognitionLanguagesAndReturnError:) func supportedRecognitionLanguages() throws -> NSArray
    @objc(results) var results: NSArray? { get }
}
@objc private protocol _VKPedido {
    @objc(results) var results: NSArray? { get }
}
@objc private protocol _VKExecutor {
    @objc(performRequests:onCGImage:orientation:error:)
    func perform(_ requests: NSArray, cgImage: CGImage, orientation: UInt32) throws
    @objc(performRequests:onCVPixelBuffer:orientation:error:)
    func perform(_ requests: NSArray, pixelBuffer: CVPixelBuffer, orientation: UInt32) throws
}
@objc private protocol _VKObservacaoTexto {
    @objc(boundingBox) var boundingBox: CGRect { get }
    @objc(topCandidates:) func topCandidates(_ n: Int) -> NSArray
}
@objc private protocol _VKTextoReconhecido {
    @objc(string) var string: NSString { get }
}
@objc private protocol _VKObservacaoCodigo {
    @objc(boundingBox) var boundingBox: CGRect { get }
    @objc(payloadStringValue) var payloadStringValue: NSString? { get }
}
@objc private protocol _VKContextoCI {
    @objc(createCGImage:fromRect:) func createCGImage(_ image: CIImage, fromRect r: CGRect) -> Unmanaged<CGImage>?
}
@objc private protocol _VKClasseContextoCI {
    @objc(contextWithOptions:) func context(options: NSDictionary?) -> AnyObject?
}
@objc private protocol _VKImagemCI {
    @objc(extent) var extent: CGRect { get }
}
@objc private protocol _VKImagemNS {
    @objc(CGImageForProposedRect:context:hints:)
    func cgImage(proposedRect: UnsafeMutablePointer<CGRect>?, context: AnyObject?, hints: NSDictionary?) -> CGImage?
}

/// uma instância nova da classe ObjC de nome `nome` (alloc + init), se ela existe no processo
private func _vkNovo(_ nome: String) -> NSObject? {
    guard let c = objc_lookUpClass(nome) as? NSObject.Type else { return nil }
    return c.init()
}
@inline(__always) private func _vkComo<P>(_ o: AnyObject, _: P.Type) -> P { unsafeBitCast(o, to: P.self) }

/// o erro da análise quando a imagem de entrada não pode ser lida (o VisionKit do macOS também falha nesse caso)
private func _vkErroImagem(_ motivo: String) -> NSError {
    NSError(domain: "com.apple.VisionKit.ImageAnalyzer", code: -1,
            userInfo: [NSLocalizedDescriptionKey: motivo])
}

// ---------------------------------------------------------------- resultado

/// um item reconhecido: uma linha de texto ou um código, com a caixa normalizada do Vision (origem embaixo à esquerda)
internal struct _VKItem: Hashable {
    enum Tipo: Hashable { case texto, codigo }
    let tipo: Tipo
    let texto: String
    let caixa: CGRect
}

@available(macOS 13.0, *)
final public class ImageAnalysis {
    internal let _itens: [_VKItem]
    internal let _tipos: ImageAnalyzer.AnalysisTypes
    internal let _tamanho: CGSize

    internal init(itens: [_VKItem], tipos: ImageAnalyzer.AnalysisTypes, tamanho: CGSize) {
        _itens = itens; _tipos = tipos; _tamanho = tamanho
    }

    internal var _linhas: [_VKItem] { _itens.filter { $0.tipo == .texto } }
    internal var _codigos: [_VKItem] { _itens.filter { $0.tipo == .codigo } }

    /// o texto reconhecido, uma linha por observação, de cima para baixo
    final public var transcript: String { _linhas.map(\.texto).joined(separator: "\n") }

    final public func hasResults(for analysisTypes: ImageAnalyzer.AnalysisTypes) -> Bool {
        if analysisTypes.contains(.text), !_linhas.isEmpty { return true }
        if analysisTypes.contains(.machineReadableCode), !_codigos.isEmpty { return true }
        // .visualLookUp: sem o serviço de Visual Look Up não há resultado
        return false
    }

}

// ---------------------------------------------------------------- analisador

@available(macOS 13.0, *)
final public class ImageAnalyzer: @unchecked Sendable {
    public struct Configuration {
        public let analysisTypes: ImageAnalyzer.AnalysisTypes
        public var locales: [String]
        public init(_ types: ImageAnalyzer.AnalysisTypes) {
            analysisTypes = types
            locales = []
        }
    }

    public struct AnalysisTypes: OptionSet {
        public var rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let text = AnalysisTypes(rawValue: 1)
        public static let machineReadableCode = AnalysisTypes(rawValue: 2)
        @available(macOS 14.0, *)
        public static let visualLookUp = AnalysisTypes(rawValue: 4)
        public typealias ArrayLiteralElement = AnalysisTypes
        public typealias Element = AnalysisTypes
        public typealias RawValue = UInt
    }

    public init() {}

    /// a análise depende do reconhecimento de texto do Vision
    final public class var isSupported: Bool { objc_lookUpClass("VNRecognizeTextRequest") != nil }

    final public class var supportedTextRecognitionLanguages: [String] {
        guard let r = _vkNovo("VNRecognizeTextRequest"),
              let l = try? _vkComo(r, _VKPedidoTexto.self).supportedRecognitionLanguages() else { return [] }
        return l.compactMap { ($0 as? NSString).map { String($0) } }
    }

    final public func analyze(_ image: NSImage, orientation: CGImagePropertyOrientation,
                              configuration: ImageAnalyzer.Configuration) async throws -> ImageAnalysis {
        guard let cg = _vkComo(image, _VKImagemNS.self).cgImage(proposedRect: nil, context: nil, hints: nil) else {
            throw _vkErroImagem("A imagem não tem representação em bitmap.")
        }
        return try _analisa(.cg(cg), orientation, configuration)
    }

    final public func analyze(_ cgImage: CGImage, orientation: CGImagePropertyOrientation,
                              configuration: ImageAnalyzer.Configuration) async throws -> ImageAnalysis {
        try _analisa(.cg(cgImage), orientation, configuration)
    }

    final public func analyze(_ ciImage: CIImage, orientation: CGImagePropertyOrientation,
                              configuration: ImageAnalyzer.Configuration) async throws -> ImageAnalysis {
        guard let classe: AnyClass = objc_lookUpClass("CIContext"),
              let ctx = _vkComo(classe as AnyObject, _VKClasseContextoCI.self).context(options: nil) else {
            throw _vkErroImagem("O CoreImage não está disponível para ler a imagem.")
        }
        let extensao = _vkComo(ciImage, _VKImagemCI.self).extent
        guard !extensao.isInfinite, !extensao.isEmpty,
              let u = _vkComo(ctx, _VKContextoCI.self).createCGImage(ciImage, fromRect: extensao) else {
            throw _vkErroImagem("A CIImage não pôde ser desenhada (extensão vazia ou infinita).")
        }
        return try _analisa(.cg(u.takeRetainedValue()), orientation, configuration)
    }

    final public func analyze(_ pixelBuffer: CVPixelBuffer, orientation: CGImagePropertyOrientation,
                              configuration: ImageAnalyzer.Configuration) async throws -> ImageAnalysis {
        try _analisa(.pb(pixelBuffer), orientation, configuration)
    }

    final public func analyze(imageAt url: URL, orientation: CGImagePropertyOrientation,
                              configuration: ImageAnalyzer.Configuration) async throws -> ImageAnalysis {
        let dados = try Data(contentsOf: url)
        guard let img = NSImage(data: dados._bridgeToObjectiveC()),
              let cg = _vkComo(img, _VKImagemNS.self).cgImage(proposedRect: nil, context: nil, hints: nil) else {
            throw CocoaError(.fileReadCorruptFile)
        }
        return try _analisa(.cg(cg), orientation, configuration)
    }


    // ------------------------------------------------------------ a análise em si

    private enum _Fonte { case cg(CGImage), pb(CVPixelBuffer) }

    private func _analisa(_ fonte: _Fonte, _ orientacao: CGImagePropertyOrientation,
                          _ cfg: Configuration) throws -> ImageAnalysis {
        var pedidos: [NSObject] = []
        var texto: NSObject?, codigos: NSObject?
        if cfg.analysisTypes.contains(.text), let r = _vkNovo("VNRecognizeTextRequest") {
            let t = _vkComo(r, _VKPedidoTexto.self)
            t.setRecognitionLevel(0)            // VNRequestTextRecognitionLevelAccurate
            t.setUsesLanguageCorrection(true)
            if !cfg.locales.isEmpty { t.setRecognitionLanguages(cfg.locales.map { $0 as NSString } as NSArray) }
            pedidos.append(r); texto = r
        }
        if cfg.analysisTypes.contains(.machineReadableCode), let r = _vkNovo("VNDetectBarcodesRequest") {
            pedidos.append(r); codigos = r
        }
        var tamanho = CGSize.zero
        switch fonte {
        case .cg(let c): tamanho = CGSize(width: c.width, height: c.height)
        case .pb: break
        }
        guard !pedidos.isEmpty else { return ImageAnalysis(itens: [], tipos: cfg.analysisTypes, tamanho: tamanho) }
        guard let ex = _vkNovo("VNSequenceRequestHandler") else {
            throw _vkErroImagem("O Vision não está disponível.")
        }
        let e = _vkComo(ex, _VKExecutor.self)
        let lista = pedidos as NSArray
        switch fonte {
        case .cg(let c): try e.perform(lista, cgImage: c, orientation: orientacao.rawValue)
        case .pb(let p): try e.perform(lista, pixelBuffer: p, orientation: orientacao.rawValue)
        }
        var itens: [_VKItem] = []
        if let t = texto, let res = _vkComo(t, _VKPedido.self).results {
            for o in res {
                let obs = _vkComo(o as AnyObject, _VKObservacaoTexto.self)
                var it = obs.topCandidates(1).makeIterator()
                guard let melhor = it.next() else { continue }
                let s = String(_vkComo(melhor as AnyObject, _VKTextoReconhecido.self).string)
                if s.isEmpty { continue }
                itens.append(_VKItem(tipo: .texto, texto: s, caixa: obs.boundingBox))
            }
        }
        // ordem de leitura: de cima para baixo (maxY maior primeiro no Vision) e, na mesma faixa, da esquerda para a direita
        itens.sort { a, b in
            if abs(a.caixa.midY - b.caixa.midY) > min(a.caixa.height, b.caixa.height) / 2 { return a.caixa.midY > b.caixa.midY }
            return a.caixa.minX < b.caixa.minX
        }
        if let c = codigos, let res = _vkComo(c, _VKPedido.self).results {
            for o in res {
                let obs = _vkComo(o as AnyObject, _VKObservacaoCodigo.self)
                itens.append(_VKItem(tipo: .codigo, texto: obs.payloadStringValue.map { String($0) } ?? "",
                                     caixa: obs.boundingBox))
            }
        }
        return ImageAnalysis(itens: itens, tipos: cfg.analysisTypes, tamanho: tamanho)
    }
}
