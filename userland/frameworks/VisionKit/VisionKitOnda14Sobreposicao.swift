// mOS — VisionKit (onda 14): ImageAnalysisOverlayView e o protocolo ImageAnalysisOverlayViewDelegate, com os nomes da
// Apple. A vista guarda o estado do Live Text (tipos de interação, seleção, destaque, interface suplementar) e responde
// aos testes de ponto contra as caixas da ImageAnalysis, no retângulo da imagem dentro da vista (contentsRect). O recorte
// de sujeito (imageSubject) e o Visual Look Up dependem de serviços de aprendizado de máquina da Apple que o mOS não
// tem: sem eles a vista não acha sujeitos, e a imagem de um sujeito falha com SubjectUnavailable.imageUnavailable, como
// no macOS quando o recorte não está disponível.
import Foundation
import AppKit

@available(macOS 13.0, *)
@MainActor public protocol ImageAnalysisOverlayViewDelegate: AnyObject {
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, shouldBeginAt point: CGPoint,
                                forAnalysisType analysisType: ImageAnalysisOverlayView.InteractionTypes) -> Bool
    @MainActor func contentsRect(for overlayView: ImageAnalysisOverlayView) -> CGRect
    @MainActor func contentView(for overlayView: ImageAnalysisOverlayView) -> NSView?
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, shouldHandleKeyDownEvent event: NSEvent) -> Bool
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, shouldShowMenuForEvent event: NSEvent,
                                atPoint point: CGPoint) -> Bool
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, liveTextButtonDidChangeToVisible visible: Bool)
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView,
                                highlightSelectedItemsDidChange highlightSelectedItems: Bool)
    @available(macOS 14.0, *)
    @MainActor func textSelectionDidChange(_ overlayView: ImageAnalysisOverlayView)
    @available(macOS 14.0, *)
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, updatedMenuFor menu: NSMenu, for event: NSEvent,
                                at point: CGPoint) -> NSMenu
    @available(macOS 14.0, *)
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, needsUpdate menu: NSMenu)
    @available(macOS 14.0, *)
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, willOpen menu: NSMenu)
    @available(macOS 14.0, *)
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, didClose menu: NSMenu)
    @available(macOS 14.0, *)
    @MainActor func overlayView(_ overlayView: ImageAnalysisOverlayView, menu: NSMenu, willHighlight menuItem: NSMenuItem?)
}

// os padrões do macOS: toda interação pode começar, a imagem ocupa a vista inteira, sem vista de conteúdo, o teclado e o
// menu seguem o comportamento normal da vista, e o menu volta sem mudança
@available(macOS 13.0, *)
extension ImageAnalysisOverlayViewDelegate {
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, shouldBeginAt point: CGPoint,
                                       forAnalysisType analysisType: ImageAnalysisOverlayView.InteractionTypes) -> Bool {
        true
    }
    @MainActor public func contentsRect(for overlayView: ImageAnalysisOverlayView) -> CGRect {
        CGRect(x: 0, y: 0, width: 1, height: 1)
    }
    @MainActor public func contentView(for overlayView: ImageAnalysisOverlayView) -> NSView? { nil }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView,
                                       shouldHandleKeyDownEvent event: NSEvent) -> Bool { true }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, shouldShowMenuForEvent event: NSEvent,
                                       atPoint point: CGPoint) -> Bool { true }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, updatedMenuFor menu: NSMenu,
                                       for event: NSEvent, at point: CGPoint) -> NSMenu { menu }
    // os avisos abaixo são opcionais: o padrão é não fazer nada com eles
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView,
                                       liveTextButtonDidChangeToVisible visible: Bool) { _ = visible }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView,
                                       highlightSelectedItemsDidChange highlightSelectedItems: Bool) { _ = highlightSelectedItems }
    @MainActor public func textSelectionDidChange(_ overlayView: ImageAnalysisOverlayView) { _ = overlayView }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, needsUpdate menu: NSMenu) { _ = menu }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, willOpen menu: NSMenu) { _ = menu }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, didClose menu: NSMenu) { _ = menu }
    @MainActor public func overlayView(_ overlayView: ImageAnalysisOverlayView, menu: NSMenu,
                                       willHighlight menuItem: NSMenuItem?) { _ = menuItem }
}

@available(macOS 13.0, *)
@MainActor final public class ImageAnalysisOverlayView: NSView {
    public struct InteractionTypes: OptionSet {
        public var rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let automatic = InteractionTypes(rawValue: 1)
        @available(macOS 14.0, *)
        public static let automaticTextOnly = InteractionTypes(rawValue: 32)
        public static let textSelection = InteractionTypes(rawValue: 2)
        public static let dataDetectors = InteractionTypes(rawValue: 4)
        @available(macOS 14.0, *)
        public static let imageSubject = InteractionTypes(rawValue: 8)
        @available(macOS 14.0, *)
        public static let visualLookUp = InteractionTypes(rawValue: 16)
        public typealias ArrayLiteralElement = InteractionTypes
        public typealias Element = InteractionTypes
        public typealias RawValue = UInt
    }

    /// as tags dos itens que a vista põe no menu de contexto (valores do macOS)
    @available(macOS 14.0, *)
    public struct MenuTag {
        public static let copyImage: Int = 43100
        public static let shareImage: Int = 43101
        public static let copySubject: Int = 44100
        public static let shareSubject: Int = 44101
        public static let lookupItem: Int = 46100
        public static let recommendedAppItems: Int = 47100
    }

    @available(macOS 14.0, *)
    public enum SubjectUnavailable: Error {
        case imageUnavailable
    }

    @available(macOS 14.0, *)
    public struct Subject: Hashable {
        internal let _id: UUID
        internal let _caixa: CGRect
        internal init(id: UUID, caixa: CGRect) { _id = id; _caixa = caixa }
        /// a caixa do sujeito, no espaço da vista
        @MainActor public var bounds: CGRect { _caixa }
        /// a imagem recortada do sujeito: precisa do serviço de recorte, que o mOS não tem
        public var image: NSImage {
            get async throws { throw SubjectUnavailable.imageUnavailable }
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(_id) }
        public static func == (a: Subject, b: Subject) -> Bool { a._id == b._id }
    }

    // ------------------------------------------------------------ estado

    private var _analise: ImageAnalysis?
    private var _preferidos: InteractionTypes = []
    private var _destacado = false
    private var _suplementarOculto = false
    private var _insets = NSEdgeInsets(top: 8, left: 8, bottom: 8, right: 8)
    private var _fonte: NSFont?
    private var _selecao: [Range<String.Index>] = []
    private var _retanguloConteudo: CGRect?
    private var _botaoVisivel = false
    private var _sujeitosAnalisados = false
    private var _sujeitos: Set<Subject> = []
    private var _sujeitosDestacados: Set<Subject> = []

    @MainActor @objc override public init(frame frameRect: CGRect) {
        super.init(frame: frameRect)
    }
    @MainActor @objc required public init?(coder: NSCoder) {
        super.init(coder: coder)
    }
    // designado (no SDK é de conveniência): assim o compilador emite também o inicializador sem alocação (fc) que o
    // VisionKit do macOS exporta; para quem chama, o efeito é o mesmo de init(frame: .zero) seguido do delegate
    @MainActor public init(_ delegate: any ImageAnalysisOverlayViewDelegate) {
        super.init(frame: .zero)
        self.delegate = delegate
    }

    @MainActor weak final public var delegate: (any ImageAnalysisOverlayViewDelegate)? {
        didSet { setContentsRectNeedsUpdate() }
    }

    @MainActor @objc override final public func viewDidMoveToSuperview() {
        super.viewDidMoveToSuperview()
        setContentsRectNeedsUpdate()
    }

    @MainActor final public var analysis: ImageAnalysis? {
        get { _analise }
        set {
            _analise = newValue
            _selecao = []
            _sujeitosAnalisados = false
            _sujeitos = []
            _sujeitosDestacados = []
            _atualizaBotao()
            needsDisplay = true
        }
    }

    @MainActor final public var preferredInteractionTypes: InteractionTypes {
        get { _preferidos }
        set { _preferidos = newValue; _atualizaBotao(); needsDisplay = true }
    }

    /// os tipos pedidos que a análise atual consegue atender
    @MainActor final public var activeInteractionTypes: InteractionTypes {
        guard let a = _analise else { return [] }
        var pedidos = _preferidos
        if pedidos.contains(.automatic) { pedidos.formUnion([.textSelection, .dataDetectors, .imageSubject]) }
        if pedidos.contains(.automaticTextOnly) { pedidos.formUnion([.textSelection, .dataDetectors]) }
        var ativos: InteractionTypes = []
        let temTexto = !a._linhas.isEmpty, temCodigo = !a._codigos.isEmpty
        if pedidos.contains(.textSelection), temTexto { ativos.insert(.textSelection) }
        if pedidos.contains(.dataDetectors), temTexto || temCodigo { ativos.insert(.dataDetectors) }
        // .imageSubject e .visualLookUp ficam inativos: sem os serviços de recorte e de Visual Look Up
        return ativos
    }

    @MainActor final public var selectableItemsHighlighted: Bool {
        get { _destacado }
        set {
            guard newValue != _destacado else { return }
            _destacado = newValue
            needsDisplay = true
            delegate?.overlayView(self, highlightSelectedItemsDidChange: newValue)
        }
    }

    @MainActor weak final public var trackingImageView: NSImageView? {
        didSet { setContentsRectNeedsUpdate() }
    }

    @MainActor final public var hasActiveTextSelection: Bool { _selecao.contains { !$0.isEmpty } }

    @MainActor final public func resetSelection() {
        let t = text
        _selecao = [t.startIndex..<t.startIndex]
        needsDisplay = true
        delegate?.textSelectionDidChange(self)
    }

    @available(macOS 14.0, *)
    @MainActor final public var text: String { _analise?.transcript ?? "" }

    @available(macOS 14.0, *)
    @MainActor final public var selectedText: String {
        let t = text
        return _selecao.filter { !$0.isEmpty && $0.upperBound <= t.endIndex }.map { String(t[$0]) }.joined(separator: "\n")
    }

    @available(macOS 14.0, *)
    @MainActor final public var selectedAttributedText: AttributedString { AttributedString(selectedText) }

    @available(macOS 14.0, *)
    @MainActor final public var selectedRanges: [Range<String.Index>] {
        get { _selecao }
        set {
            let t = text
            _selecao = newValue.filter { $0.lowerBound >= t.startIndex && $0.upperBound <= t.endIndex }
            needsDisplay = true
            delegate?.textSelectionDidChange(self)
        }
    }

    /// o retângulo da imagem dentro da vista, em coordenadas unitárias (0...1)
    @MainActor final public var contentsRect: CGRect {
        if let r = _retanguloConteudo { return r }
        let r = _calculaRetanguloConteudo()
        _retanguloConteudo = r
        return r
    }

    @MainActor final public func setContentsRectNeedsUpdate() {
        _retanguloConteudo = nil
        needsDisplay = true
    }

    @MainActor final public func hasInteractiveItem(at point: CGPoint) -> Bool {
        hasText(at: point) || hasDataDetector(at: point) || hasSupplementaryInterface(at: point)
    }

    @MainActor final public func hasText(at point: CGPoint) -> Bool {
        activeInteractionTypes.contains(.textSelection) && analysisHasText(at: point)
    }

    @MainActor final public func hasDataDetector(at point: CGPoint) -> Bool {
        guard activeInteractionTypes.contains(.dataDetectors), let a = _analise, let p = _pontoNormalizado(point) else { return false }
        if a._codigos.contains(where: { _acerta($0.caixa, p) }) { return true }
        return a._linhas.contains { _acerta($0.caixa, p) && _temDadoDetectavel($0.texto) }
    }

    @MainActor final public func hasSupplementaryInterface(at point: CGPoint) -> Bool {
        liveTextButtonVisible && _retanguloBotao().contains(point)
    }

    @MainActor final public func analysisHasText(at point: CGPoint) -> Bool {
        guard let a = _analise, let p = _pontoNormalizado(point) else { return false }
        return a._linhas.contains { _acerta($0.caixa, p) }
    }

    @MainActor final public var liveTextButtonVisible: Bool { _botaoVisivel }

    @MainActor final public var isSupplementaryInterfaceHidden: Bool {
        get { _suplementarOculto }
        set { _suplementarOculto = newValue; _atualizaBotao() }
    }

    @MainActor final public func setSupplementaryInterfaceHidden(_ hidden: Bool, animated: Bool) {
        // sem animação no compositor do mOS: o estado muda na hora nos dois casos
        _ = animated
        isSupplementaryInterfaceHidden = hidden
    }

    @MainActor final public var supplementaryInterfaceContentInsets: NSEdgeInsets {
        get { _insets }
        set { _insets = newValue; needsDisplay = true }
    }

    @MainActor final public var supplementaryInterfaceFont: NSFont? {
        get { _fonte }
        set { _fonte = newValue; needsDisplay = true }
    }

    @available(macOS 14.0, *)
    @MainActor final public func beginSubjectAnalysisIfNecessary() {
        guard !_sujeitosAnalisados, _analise != nil else { return }
        // sem o serviço de recorte de sujeito a análise termina sem sujeitos
        _sujeitosAnalisados = true
        _sujeitos = []
    }

    @available(macOS 14.0, *)
    @MainActor final public var subjects: Set<Subject> {
        get async {
            beginSubjectAnalysisIfNecessary()
            return _sujeitos
        }
    }

    @available(macOS 14.0, *)
    @MainActor final public var highlightedSubjects: Set<Subject> {
        get { _sujeitosDestacados }
        set { _sujeitosDestacados = newValue.intersection(_sujeitos); needsDisplay = true }
    }

    @available(macOS 14.0, *)
    @MainActor final public func subject(at point: CGPoint) async -> Subject? {
        beginSubjectAnalysisIfNecessary()
        return _sujeitos.first { $0._caixa.contains(point) }
    }

    @available(macOS 14.0, *)
    @MainActor final public func image(for subjects: Set<Subject>) async throws -> NSImage {
        beginSubjectAnalysisIfNecessary()
        // o recorte precisa de pelo menos um sujeito desta análise e do serviço de recorte
        throw SubjectUnavailable.imageUnavailable
    }

    // ------------------------------------------------------------ geometria

    private func _calculaRetanguloConteudo() -> CGRect {
        let unidade = CGRect(x: 0, y: 0, width: 1, height: 1)
        if let iv = trackingImageView, let img = iv.image {
            // a imagem em "aspect fit" dentro da vista de imagem que esta vista acompanha
            let caixa = iv.bounds.size, tam = img.size
            guard caixa.width > 0, caixa.height > 0, tam.width > 0, tam.height > 0 else { return unidade }
            let e = min(caixa.width / tam.width, caixa.height / tam.height)
            let w = tam.width * e / caixa.width, h = tam.height * e / caixa.height
            return CGRect(x: (1 - w) / 2, y: (1 - h) / 2, width: w, height: h)
        }
        return delegate?.contentsRect(for: self) ?? unidade
    }

    /// o retângulo da imagem no espaço da vista
    private func _retanguloImagem() -> CGRect {
        let b = bounds, c = contentsRect
        return CGRect(x: b.minX + c.minX * b.width, y: b.minY + c.minY * b.height,
                      width: c.width * b.width, height: c.height * b.height)
    }

    /// o ponto da vista no espaço normalizado do Vision (origem embaixo à esquerda)
    private func _pontoNormalizado(_ p: CGPoint) -> CGPoint? {
        let r = _retanguloImagem()
        guard r.width > 0, r.height > 0 else { return nil }
        let u = (p.x - r.minX) / r.width
        var v = (p.y - r.minY) / r.height
        if isFlipped { v = 1 - v }
        return CGPoint(x: u, y: v)
    }

    /// a caixa de uma linha, com uma folga de meia altura em volta, como o alvo de clique do Live Text
    private func _acerta(_ caixa: CGRect, _ p: CGPoint) -> Bool {
        let folga = caixa.height / 2
        return caixa.insetBy(dx: -folga, dy: -folga).contains(p)
    }

    /// o botão do Live Text fica no canto inferior direito da imagem, dentro das margens
    private func _retanguloBotao() -> CGRect {
        let r = _retanguloImagem(), lado: CGFloat = 28
        let x = r.maxX - _insets.right - lado
        let y = isFlipped ? r.maxY - _insets.bottom - lado : r.minY + _insets.bottom
        return CGRect(x: x, y: y, width: lado, height: lado)
    }

    /// um dado que o detector de dados do Live Text sublinha: endereço web ou de e-mail, ou número de telefone
    private func _temDadoDetectavel(_ s: String) -> Bool {
        for palavra in s.split(whereSeparator: { $0 == " " || $0 == "\t" }) {
            let w = palavra.lowercased()
            if w.contains("://") || w.hasPrefix("www.") { return true }
            if let a = w.firstIndex(of: "@"), a != w.startIndex, w[w.index(after: a)...].contains(".") { return true }
        }
        var digitos = 0
        for c in s.unicodeScalars {
            if c.properties.numericType == .decimal { digitos += 1 }
            else if !"+-() .".unicodeScalars.contains(c) { digitos = 0 }
            if digitos >= 7 { return true }
        }
        return false
    }

    private func _atualizaBotao() {
        let visivel = !_suplementarOculto && !activeInteractionTypes.isEmpty
        guard visivel != _botaoVisivel else { return }
        _botaoVisivel = visivel
        delegate?.overlayView(self, liveTextButtonDidChangeToVisible: visivel)
    }
}

@available(macOS 14.0, *)
extension ImageAnalysisOverlayView.SubjectUnavailable: Equatable {}
@available(macOS 14.0, *)
extension ImageAnalysisOverlayView.SubjectUnavailable: Hashable {}
