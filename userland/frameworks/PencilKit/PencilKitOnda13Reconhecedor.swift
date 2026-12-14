// mOS — PencilKit em Swift, parte 6: o reconhecedor de escrita à mão (PKStrokeRecognizer).
// O do macOS roda um modelo de reconhecimento de escrita do sistema. O mOS não tem esse modelo, então o reconhecedor faz
// o que o macOS faz quando nenhum idioma pedido tem modelo instalado: nenhum idioma suportado
// (supportedLanguages vazio, recognitionVersion 0), languages vazio, nenhum texto reconhecido (nil) e nenhuma busca
// encontrada ([]). O desenho guardado e a atualização dele funcionam de verdade.
import Foundation
import CoreGraphics

public actor PKStrokeRecognizer {
    public init(preferredLanguages: [Locale.Language]? = nil) {
        let suportados = PKStrokeRecognizer.supportedLanguages
        var langs: [Locale.Language] = []
        for l in preferredLanguages ?? [] where suportados.contains(l) { langs.append(l) }
        self.languages = langs
        self.drawing = PKDrawing()
    }

    /// Os idiomas com modelo de reconhecimento instalado: nenhum no mOS.
    public static var supportedLanguages: Set<Locale.Language> { [] }

    /// A versão do modelo; 0 quando não há modelo.
    public static var recognitionVersion: Int { 0 }

    /// Os idiomas pedidos que têm modelo, na ordem pedida.
    public let languages: [Locale.Language]

    public private(set) var drawing: PKDrawing

    public func updateDrawing(_ drawing: PKDrawing) async {
        self.drawing = drawing
    }

    /// O texto dos traços (todos, se strokeIDs é nil); nil quando nada é reconhecido.
    public func recognizedText(strokeIDs: Set<UUID>? = nil) async -> String? {
        // sem modelo de escrita instalado (languages vazio), nenhum traço vira texto
        nil
    }

    public var indexableContent: String? {
        get async { await recognizedText(strokeIDs: nil) }
    }

    public struct SearchResult: Sendable {
        public let strokes: Set<UUID>
        public let bounds: CGRect
    }

    public func search(_ query: String, fullWordsOnly: Bool = false, caseMatchingOnly: Bool = false) async -> [PKStrokeRecognizer.SearchResult] {
        guard !query.isEmpty, let texto = await recognizedText(strokeIDs: nil) else { return [] }
        let opcoes: String.CompareOptions = caseMatchingOnly ? [] : [.caseInsensitive]
        guard texto.range(of: query, options: opcoes) != nil else { return [] }
        var ids = Set<UUID>()
        var caixa = CGRect.null
        for s in drawing.strokes { ids.insert(s._id); caixa = caixa.union(s.renderBounds) }
        return [SearchResult(strokes: ids, bounds: caixa)]
    }
}
