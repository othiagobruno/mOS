// mOS — overlay Swift do Vision: DocumentObservation (RecognizeDocumentsRequest). O libSystem não tem o modelo de
// estrutura de documento do macOS; o documento é montado aqui a partir das linhas do VNRecognizeTextRequest e dos
// códigos do VNDetectBarcodesRequest: as linhas vizinhas e alinhadas viram parágrafos, o parágrafo de letra bem maior
// no topo vira o título, os parágrafos que começam com marcador (•, -, 1., a), (1)...) viram listas, e o alinhamento
// sai das bordas das linhas. A grade de tabelas não é detectada (tables fica vazio) e não há caixas por palavra
// (words é nil). DataDetectorMatch/detectedData ficam de fora: o mOS não tem o módulo DataDetection.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia

/// as medidas de uma linha em coordenadas normalizadas (y para cima)
internal struct _VNLinhaDoc {
    let obs: RecognizedTextObservation
    let topo: Double, base: Double, esq: Double, dir: Double
    var altura: Double { max(0, topo - base) }
    var centro: Double { (esq + dir) / 2 }
    init(_ o: RecognizedTextObservation) {
        obs = o
        topo = max(_vnD(o.topLeft.y), _vnD(o.topRight.y))
        base = min(_vnD(o.bottomLeft.y), _vnD(o.bottomRight.y))
        esq = min(_vnD(o.topLeft.x), _vnD(o.bottomLeft.x))
        dir = max(_vnD(o.topRight.x), _vnD(o.bottomRight.x))
    }
}

/// o contorno retangular que cobre as caixas dadas (x0, y0, x1, y1), ou a imagem inteira
internal func _vnRegiaoCaixas(_ caixas: [(Double, Double, Double, Double)]) -> _VNContorno {
    guard let p = caixas.first else {
        return _VNContorno(quad: [NormalizedPoint(x: 0, y: 1), NormalizedPoint(x: 1, y: 1),
                                  NormalizedPoint(x: 1, y: 0), NormalizedPoint(x: 0, y: 0)])
    }
    var x0 = p.0, y0 = p.1, x1 = p.2, y1 = p.3
    for c in caixas.dropFirst() { x0 = min(x0, c.0); y0 = min(y0, c.1); x1 = max(x1, c.2); y1 = max(y1, c.3) }
    return _VNContorno(quad: [NormalizedPoint(x: CGFloat(x0), y: CGFloat(y1)), NormalizedPoint(x: CGFloat(x1), y: CGFloat(y1)),
                              NormalizedPoint(x: CGFloat(x1), y: CGFloat(y0)), NormalizedPoint(x: CGFloat(x0), y: CGFloat(y0))])
}

/// o marcador de item de lista no começo do texto: (tipo, marcador, resto)
internal func _vnMarcador(_ s: String) -> (DocumentObservation.Container.List.Marker, String, String)? {
    let t = s.drop(while: { $0 == " " })
    guard let c0 = t.first else { return nil }
    func resto(_ n: Int) -> String { String(t.dropFirst(n)).trimmingCharacters(in: .whitespaces) }
    if "•◦▪‣●∙·".contains(c0) { return (.bullet, String(c0), resto(1)) }
    if "-–—".contains(c0), t.dropFirst().first == " " { return (.hyphen, String(c0), resto(1)) }
    // (1) ou (a)
    if c0 == "(", let fim = t.firstIndex(of: ")") {
        let dentro = t[t.index(after: t.startIndex)..<fim]
        if !dentro.isEmpty, dentro.allSatisfy({ $0.isASCII && $0.isNumber }) {
            let n = t.distance(from: t.startIndex, to: fim) + 1
            return (.decorativeDecimal, String(t.prefix(n)), resto(n))
        }
    }
    // 1. 1) 1.2. — algarismos e pontos até o espaço
    if c0.isASCII && c0.isNumber {
        var n = 0, ultimo: Character = " "
        for ch in t {
            if ch.isASCII && ch.isNumber { n += 1; ultimo = ch; continue }
            if ch == "." { n += 1; ultimo = ch; continue }
            if ch == ")" { n += 1; ultimo = ch }
            break
        }
        // termina em "." ou ")" (assim "1,5 kg" e "2024 foi" não viram item); pontos internos fazem o 1.2.
        guard n < t.count, t.dropFirst(n).first == " ", ultimo == "." || ultimo == ")" else { return nil }
        let marca = String(t.prefix(n))
        let interno = marca.dropLast().contains(".")
        return (interno ? .compositeDecimal : .decimal, marca, resto(n))
    }
    // a. a) A. A)
    if c0.isASCII && c0.isLetter, let c1 = t.dropFirst().first, c1 == "." || c1 == ")", t.dropFirst(2).first == " " {
        return (c0.isLowercase ? .lowercaseLatin : .uppercaseLatin, String(t.prefix(2)), resto(2))
    }
    return nil
}

public struct DocumentObservation : VisionObservation {
    public struct Container : BoundingRegionProviding, Sendable, Equatable, Hashable, Codable {
        public struct Table : BoundingRegionProviding, Sendable, Equatable, Hashable, Codable {
            public struct Cell : Sendable, Equatable, Hashable, Codable {
                internal let _conteudo: DocumentObservation.Container
                internal let _linhas: ClosedRange<Int>
                internal let _colunas: ClosedRange<Int>
                public var content: DocumentObservation.Container { _conteudo }
                public var rowRange: ClosedRange<Int> { _linhas }
                public var columnRange: ClosedRange<Int> { _colunas }
            }
            internal let _celulas: [DocumentObservation.Container.Table.Cell]
            internal let _nLinhas: Int
            internal let _nColunas: Int
            internal let _regiao: _VNContorno
            /// as células de cada linha (uma célula mesclada aparece em todas as linhas que ela cobre)
            public var rows: [[DocumentObservation.Container.Table.Cell]] {
                (0..<max(0, _nLinhas)).map { r in _celulas.filter { $0._linhas.contains(r) } }
            }
            public var columns: [[DocumentObservation.Container.Table.Cell]] {
                (0..<max(0, _nColunas)).map { c in _celulas.filter { $0._colunas.contains(c) } }
            }
            public func cell(row: Int, col: Int) -> DocumentObservation.Container.Table.Cell? {
                _celulas.first { $0._linhas.contains(row) && $0._colunas.contains(col) }
            }
            public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _regiao) }
        }
        public struct List : BoundingRegionProviding, Sendable, Equatable, Hashable, Codable {
            public struct Item : Sendable, Equatable, Hashable, Codable {
                internal let _conteudo: DocumentObservation.Container
                internal let _tipo: DocumentObservation.Container.List.Marker?
                internal let _marca: String
                internal let _texto: String
                public var content: DocumentObservation.Container { _conteudo }
                public var markerType: DocumentObservation.Container.List.Marker? { _tipo }
                public var markerString: String { _marca }
                public var itemString: String { _texto }
            }
            public enum Marker : Sendable, Equatable, Hashable, Codable {
                case bullet
                case hyphen
                case lowercaseLatin
                case uppercaseLatin
                case decimal
                case decorativeDecimal
                case compositeDecimal
            }
            internal let _itens: [DocumentObservation.Container.List.Item]
            internal let _regiao: _VNContorno
            public var items: [DocumentObservation.Container.List.Item] { _itens }
            public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _regiao) }
        }
        public struct Text : BoundingRegionProviding, Sendable, Equatable, Hashable, Codable {
            public enum Alignment : Sendable, Equatable, Hashable, Codable {
                case center
                case leading
                case trailing
            }
            internal let _linhas: [RecognizedTextObservation]
            internal let _alinhamento: DocumentObservation.Container.Text.Alignment?
            internal let _regiao: _VNContorno
            public var lines: [RecognizedTextObservation] { _linhas }
            /// o reconhecedor do libSystem dá caixas por linha, não por palavra
            public var words: [RecognizedTextObservation]? { nil }
            public var textAlignment: DocumentObservation.Container.Text.Alignment? { _alinhamento }
            public var transcript: String { _linhas.map { $0.transcript }.joined(separator: "\n") }
            public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _regiao) }
            /// a região do trecho: dentro de uma linha, a fração dos caracteres; em várias, o retângulo que as cobre
            public func boundingRegion(for range: Range<String.Index>) -> NormalizedRegion? {
                let t = transcript
                guard range.lowerBound >= t.startIndex, range.upperBound <= t.endIndex else { return nil }
                let a = t.distance(from: t.startIndex, to: range.lowerBound)
                let b = t.distance(from: t.startIndex, to: range.upperBound)
                var inicio = 0
                var caixas: [(Double, Double, Double, Double)] = []
                var unica: NormalizedRegion? = nil
                var tocadas = 0
                for l in _linhas {
                    let s = l.transcript, n = s.count
                    let fim = inicio + n
                    let ia = max(a, inicio), ib = min(b, fim)
                    if ia < ib || (a == b && a >= inicio && a <= fim) {
                        tocadas += 1
                        let ra = s.index(s.startIndex, offsetBy: ia - inicio), rb = s.index(s.startIndex, offsetBy: max(ia, ib) - inicio)
                        if let r = l.topCandidates(1).first?.boundingBox(for: ra..<rb) {
                            unica = NormalizedRegion(_c: _VNContorno(quad: [r.topLeft, r.topRight, r.bottomRight, r.bottomLeft]))
                            let d = _VNLinhaDoc(l)
                            let x0 = min(_vnD(r.topLeft.x), _vnD(r.bottomLeft.x)), x1 = max(_vnD(r.topRight.x), _vnD(r.bottomRight.x))
                            caixas.append((x0, d.base, x1, d.topo))
                        }
                    }
                    inicio = fim + 1                                     // o "\n" entre as linhas
                }
                if tocadas == 1 { return unica }
                return caixas.isEmpty ? nil : NormalizedRegion(_c: _vnRegiaoCaixas(caixas))
            }
        }
        internal let _titulo: DocumentObservation.Container.Text?
        internal let _texto: DocumentObservation.Container.Text
        internal let _paragrafos: [DocumentObservation.Container.Text]
        internal let _codigos: [BarcodeObservation]
        internal let _tabelas: [DocumentObservation.Container.Table]
        internal let _listas: [DocumentObservation.Container.List]
        internal let _regiao: _VNContorno
        public var title: DocumentObservation.Container.Text? { _titulo }
        public var text: DocumentObservation.Container.Text { _texto }
        public var paragraphs: [DocumentObservation.Container.Text] { _paragrafos }
        public var barcodes: [BarcodeObservation] { _codigos }
        /// a grade de tabelas não é detectada pelo mOS
        public var tables: [DocumentObservation.Container.Table] { _tabelas }
        public var lists: [DocumentObservation.Container.List] { _listas }
        public var boundingRegion: NormalizedRegion { NormalizedRegion(_c: _regiao) }
    }
    internal var _c: _VNComum
    public let document: DocumentObservation.Container
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String {
        "DocumentObservation(confidence: \(confidence), paragraphs: \(document.paragraphs.count), lists: \(document.lists.count), barcodes: \(document.barcodes.count))"
    }
    internal init(linhas: [RecognizedTextObservation], codigos: [BarcodeObservation], descritor: RequestDescriptor?) {
        let conf: Float = linhas.isEmpty ? 1 : linhas.map { $0.confidence }.reduce(0, +) / Float(linhas.count)
        _c = _VNComum(confianca: conf, descritor: descritor)
        document = DocumentObservation._montar(linhas, codigos)
    }

    /// o alinhamento das linhas de um parágrafo, pela borda que menos varia
    internal static func _alinhamento(_ ls: [_VNLinhaDoc]) -> Container.Text.Alignment? {
        guard ls.count > 1 else { return nil }
        func desvio(_ v: [Double]) -> Double {
            let m = v.reduce(0, +) / Double(v.count)
            return (v.map { ($0 - m) * ($0 - m) }.reduce(0, +) / Double(v.count)).squareRoot()
        }
        let h = ls.map { $0.altura }.reduce(0, +) / Double(ls.count)
        let e = desvio(ls.map { $0.esq }), d = desvio(ls.map { $0.dir }), c = desvio(ls.map { $0.centro })
        let tol = max(h * 0.5, 0.002)
        if e <= tol && e <= d && e <= c { return .leading }
        if c <= tol && c < e && c <= d { return .center }
        if d <= tol && d < e { return .trailing }
        return e <= tol ? .leading : nil
    }
    internal static func _texto(_ ls: [_VNLinhaDoc]) -> Container.Text {
        Container.Text(_linhas: ls.map { $0.obs }, _alinhamento: _alinhamento(ls),
                       _regiao: _vnRegiaoCaixas(ls.map { ($0.esq, $0.base, $0.dir, $0.topo) }))
    }
    internal static func _vazio(_ t: Container.Text, _ regiao: _VNContorno) -> Container {
        Container(_titulo: nil, _texto: t, _paragrafos: [t], _codigos: [], _tabelas: [], _listas: [], _regiao: regiao)
    }

    /// monta o documento: ordem de leitura de cima para baixo, parágrafos por proximidade e alinhamento
    internal static func _montar(_ linhas: [RecognizedTextObservation], _ codigos: [BarcodeObservation]) -> Container {
        let ls = linhas.map { _VNLinhaDoc($0) }.sorted { a, b in
            abs(a.topo - b.topo) > min(a.altura, b.altura) * 0.5 ? a.topo > b.topo : a.esq < b.esq
        }
        var grupos: [[_VNLinhaDoc]] = []
        for l in ls {
            if var g = grupos.last, let u = g.last {
                let h = max(u.altura, l.altura)
                let vao = u.base - l.topo                                    // espaço entre a linha de cima e esta
                let sobrepoe = min(u.dir, l.dir) > max(u.esq, l.esq)
                let mesmaLetra = abs(u.altura - l.altura) <= h * 0.35
                if vao < h * 0.9, vao > -h * 0.6, sobrepoe, mesmaLetra, _vnMarcador(l.obs.transcript) == nil {
                    g.append(l); grupos[grupos.count - 1] = g; continue
                }
            }
            grupos.append([l])
        }
        var caixas = ls.map { ($0.esq, $0.base, $0.dir, $0.topo) }
        for c in codigos {
            let b = c.boundingBox
            caixas.append((_vnD(b.origin.x), _vnD(b.origin.y), _vnD(b.origin.x) + _vnD(b.width), _vnD(b.origin.y) + _vnD(b.height)))
        }
        let regiao = _vnRegiaoCaixas(caixas)
        let paragrafos = grupos.map { _texto($0) }

        // título: o primeiro parágrafo, curto, com letra bem maior que a mediana do resto
        var titulo: Container.Text? = nil
        if grupos.count > 1, let g0 = grupos.first, g0.count <= 2 {
            let resto = grupos.dropFirst().flatMap { $0 }.map { $0.altura }.sorted()
            let mediana = resto[resto.count / 2]
            let h0 = g0.map { $0.altura }.reduce(0, +) / Double(g0.count)
            if mediana > 0, h0 >= mediana * 1.4 { titulo = paragrafos[0] }
        }

        // listas: parágrafos seguidos que começam com marcador
        var listas: [Container.List] = []
        var itens: [Container.List.Item] = []
        var caixasLista: [(Double, Double, Double, Double)] = []
        func fecharLista() {
            if !itens.isEmpty { listas.append(Container.List(_itens: itens, _regiao: _vnRegiaoCaixas(caixasLista))) }
            itens = []; caixasLista = []
        }
        for (i, g) in grupos.enumerated() {
            guard let m = _vnMarcador(g[0].obs.transcript) else { fecharLista(); continue }
            let t = paragrafos[i]
            let corpo = ([m.2] + g.dropFirst().map { $0.obs.transcript }).joined(separator: "\n")
            itens.append(Container.List.Item(_conteudo: _vazio(t, t._regiao), _tipo: m.0, _marca: m.1, _texto: corpo))
            caixasLista += g.map { ($0.esq, $0.base, $0.dir, $0.topo) }
        }
        fecharLista()

        return Container(_titulo: titulo, _texto: _texto(ls), _paragrafos: paragrafos, _codigos: codigos,
                         _tabelas: [], _listas: listas, _regiao: regiao)
    }
}
