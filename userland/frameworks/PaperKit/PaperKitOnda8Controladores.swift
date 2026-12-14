// mOS — PaperKit (onda 8): PaperMarkupViewController (a tela que mostra e edita um PaperMarkup) e
// MarkupToolbarViewController (a barra com as formas, a caixa de texto, a linha e os modos do ponteiro), com os
// delegados e a observação (Observation) do macOS.
//
// A tela desenha a anotação com o mesmo desenho do PaperMarkup.draw, mostra os adornos e, no modo de seleção, escolhe
// o elemento de cima com um clique e o arrasta (quando ele aceita .move e a tela é editável). O desenho à mão livre é
// do PencilKit (PKTool, PKStroke), que o mOS ainda não tem em Swift: no modo .drawing a tela avisa o delegado do
// começo do gesto (paperMarkupViewControllerDidBeginDrawing), mas não cria traços.

import Foundation
import CoreGraphics
import AppKit
import Observation

// MARK: - PaperMarkupViewController

@objc @available(macOS 26.0, *)
@MainActor public class PaperMarkupViewController: NSViewController {

    final public class ScrollConfiguration {
        internal let _registro = ObservationRegistrar()
        internal weak var dono: PaperMarkupViewController?

        internal init() {}

        private var _indicadores: Axis = .both
        private var _quica: Axis = .both
        private var _sempreQuica: Axis = []
        private var _quicaZoom = true
        private var _margem = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
        private var _rolagem = true
        private var _travaDirecao = false
        private var _rolaAoTopo = true
        private var _margemVertical = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
        private var _margemHorizontal = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)

        final public var visibleScrollIndicators: PaperMarkupViewController.ScrollConfiguration.Axis {
            get { _registro.access(self, keyPath: \.visibleScrollIndicators); return _indicadores }
            set { _registro.withMutation(of: self, keyPath: \.visibleScrollIndicators) { _indicadores = newValue } }
        }
        final public var bounces: PaperMarkupViewController.ScrollConfiguration.Axis {
            get { _registro.access(self, keyPath: \.bounces); return _quica }
            set { _registro.withMutation(of: self, keyPath: \.bounces) { _quica = newValue } }
        }
        final public var alwaysBounces: PaperMarkupViewController.ScrollConfiguration.Axis {
            get { _registro.access(self, keyPath: \.alwaysBounces); return _sempreQuica }
            set { _registro.withMutation(of: self, keyPath: \.alwaysBounces) { _sempreQuica = newValue } }
        }
        final public var bouncesZoom: Bool {
            get { _registro.access(self, keyPath: \.bouncesZoom); return _quicaZoom }
            set { _registro.withMutation(of: self, keyPath: \.bouncesZoom) { _quicaZoom = newValue } }
        }
        final public var contentInset: NSEdgeInsets {
            get { _registro.access(self, keyPath: \.contentInset); return _margem }
            set { _registro.withMutation(of: self, keyPath: \.contentInset) { _margem = newValue } }
        }
        final public var isScrollEnabled: Bool {
            get { _registro.access(self, keyPath: \.isScrollEnabled); return _rolagem }
            set { _registro.withMutation(of: self, keyPath: \.isScrollEnabled) { _rolagem = newValue } }
        }
        final public var isDirectionalLockEnabled: Bool {
            get { _registro.access(self, keyPath: \.isDirectionalLockEnabled); return _travaDirecao }
            set { _registro.withMutation(of: self, keyPath: \.isDirectionalLockEnabled) { _travaDirecao = newValue } }
        }
        final public var scrollsToTop: Bool {
            get { _registro.access(self, keyPath: \.scrollsToTop); return _rolaAoTopo }
            set { _registro.withMutation(of: self, keyPath: \.scrollsToTop) { _rolaAoTopo = newValue } }
        }
        final public var verticalScrollIndicatorInsets: NSEdgeInsets {
            get { _registro.access(self, keyPath: \.verticalScrollIndicatorInsets); return _margemVertical }
            set { _registro.withMutation(of: self, keyPath: \.verticalScrollIndicatorInsets) { _margemVertical = newValue } }
        }
        final public var horizontalScrollIndicatorInsets: NSEdgeInsets {
            get { _registro.access(self, keyPath: \.horizontalScrollIndicatorInsets); return _margemHorizontal }
            set { _registro.withMutation(of: self, keyPath: \.horizontalScrollIndicatorInsets) { _margemHorizontal = newValue } }
        }
        /// A ampliação atual da tela (a mesma do contentVisibleFrame); muda dentro do zoomRange do controlador.
        final public var zoomScale: CGFloat {
            get {
                _registro.access(self, keyPath: \.zoomScale)
                return MainActor.assumeIsolated { dono?.ampliacaoAtual ?? 1 }
            }
            set {
                _registro.withMutation(of: self, keyPath: \.zoomScale) {
                    MainActor.assumeIsolated { dono?.ampliar(para: newValue) }
                }
            }
        }
    }

    internal let _registro = ObservationRegistrar()
    private var _configuracaoDeRolagem = ScrollConfiguration()

    public var scrollConfiguration: PaperMarkupViewController.ScrollConfiguration {
        _registro.access(self, keyPath: \.scrollConfiguration)
        return _configuracaoDeRolagem
    }

    public override func loadView() {
        let tela = PKTelaDaAnotacao(frame: CGRect(x: 0, y: 0, width: 640, height: 480))
        tela.controlador = self
        view = tela
        _contentView = tela
    }

    public override func viewDidAppear() {
        super.viewDidAppear()
        redesenhar()
    }

    public protocol Delegate: AnyObject {
        func paperMarkupViewControllerDidChangeMarkup(_ paperMarkupViewController: PaperMarkupViewController)
        func paperMarkupViewControllerDidChangeSelection(_ paperMarkupViewController: PaperMarkupViewController)
        func paperMarkupViewControllerDidBeginDrawing(_ paperMarkupViewController: PaperMarkupViewController)
        func paperMarkupViewControllerDidChangeContentVisibleFrame(_ paperMarkupViewController: PaperMarkupViewController)
        func paperMarkupViewController(_ paperMarkupViewController: PaperMarkupViewController, didTapAdornmentWithID id: UUID)
        func paperMarkupViewController(_ paperMarkupViewController: PaperMarkupViewController,
                                       willUpdateAdornmentWithID id: UUID,
                                       toProposedAnchor proposedAnchor: MarkupAdornment.Anchor) -> MarkupAdornment.Anchor?
        func paperMarkupViewController(_ paperMarkupViewController: PaperMarkupViewController,
                                       didUpdateAdornmentWithID id: UUID, toAnchor anchor: MarkupAdornment.Anchor)
    }

    public weak var delegate: (any PaperMarkupViewController.Delegate)? {
        get { _registro.access(self, keyPath: \.delegate); return _delegado }
        set { _registro.withMutation(of: self, keyPath: \.delegate) { _delegado = newValue } }
    }
    private weak var _delegado: (any PaperMarkupViewController.Delegate)?

    public init(markup: PaperMarkup? = nil, supportedFeatureSet: FeatureSet) {
        self.supportedFeatureSet = supportedFeatureSet
        self._markup = markup
        super.init(nibName: nil, bundle: nil)
        _configuracaoDeRolagem.dono = self
    }

    /// O inicializador do NSViewController com a String do Swift (a assinatura do SDK). O de NSString logo abaixo é o
    /// que o runtime ObjC chama (initWithNibName:bundle:): o importador do mOS não faz a ponte de NSString para String.
    /// Os dois começam com o conjunto de recursos mais recente.
    @_disfavoredOverload
    public init(nibName nibNameOrNil: String?, bundle nibBundleOrNil: Bundle?) {
        self.supportedFeatureSet = .latest
        super.init(nibName: nibNameOrNil.map { $0 as NSString }, bundle: nibBundleOrNil)
        _configuracaoDeRolagem.dono = self
    }

    public override init(nibName nibNameOrNil: NSString?, bundle nibBundleOrNil: Bundle?) {
        self.supportedFeatureSet = .latest
        super.init(nibName: nibNameOrNil, bundle: nibBundleOrNil)
        _configuracaoDeRolagem.dono = self
    }

    public required override init?(coder: NSCoder) {
        self.supportedFeatureSet = .latest
        super.init(coder: coder)
        _configuracaoDeRolagem.dono = self
    }

    public override var acceptsFirstResponder: Bool { true }

    private var _markup: PaperMarkup?
    public var markup: PaperMarkup? {
        get { _registro.access(self, keyPath: \.markup); return _markup }
        set {
            _registro.withMutation(of: self, keyPath: \.markup) { _markup = newValue }
            let ids = Set(newValue?.subelements.ids ?? MarkupOrderedSet().ids)
            if !_selecao.isSubset(of: ids) { selection = _selecao.intersection(ids) }
            redesenhar()
        }
    }

    private var _contentView: NSView?
    /// A vista onde a anotação é desenhada (a vista do controlador, depois do loadView).
    public var contentView: NSView? {
        get { _registro.access(self, keyPath: \.contentView); return _contentView }
        set { _registro.withMutation(of: self, keyPath: \.contentView) { _contentView = newValue } }
    }

    private var _editavel = true
    public var isEditable: Bool {
        get { _registro.access(self, keyPath: \.isEditable); return _editavel }
        set { _registro.withMutation(of: self, keyPath: \.isEditable) { _editavel = newValue } }
    }

    private var _modo: TouchMode = .selection
    public var indirectPointerTouchMode: PaperMarkupViewController.TouchMode {
        get { _registro.access(self, keyPath: \.indirectPointerTouchMode); return _modo }
        set { _registro.withMutation(of: self, keyPath: \.indirectPointerTouchMode) { _modo = newValue } }
    }

    /// Um quadro para inserir conteúdo do tamanho dado: centrado na parte visível, reduzido até caber nela.
    public func suggestedFrameForInserting(contentInFrame frame: CGRect) -> CGRect {
        let visivel = contentVisibleFrame
        guard !visivel.isNull, visivel.width > 0, visivel.height > 0 else { return frame }
        var w = frame.width, h = frame.height
        let limiteW = visivel.width * 0.8, limiteH = visivel.height * 0.8
        if w > limiteW || h > limiteH {
            let k = Swift.min(limiteW / Swift.max(w, 1), limiteH / Swift.max(h, 1))
            w *= k; h *= k
        }
        return CGRect(x: visivel.midX - w / 2, y: visivel.midY - h / 2, width: w, height: h)
    }

    private var _selecao = Set<MarkupOrderedSet.ElementID>()
    public var selection: Set<MarkupOrderedSet.ElementID> {
        get { _registro.access(self, keyPath: \.selection); return _selecao }
        set {
            guard newValue != _selecao else { return }
            _registro.withMutation(of: self, keyPath: \.selection) { _selecao = newValue }
            delegate?.paperMarkupViewControllerDidChangeSelection(self)
            redesenhar()
        }
    }

    /// Os elementos selecionados, como uma anotação com a mesma área. Atribuir troca esses elementos pelos dados.
    public var selectedMarkup: PaperMarkup {
        get {
            _registro.access(self, keyPath: \.selectedMarkup)
            var m = PaperMarkup(bounds: _markup?.bounds ?? .zero)
            if let atual = _markup {
                for e in atual.subelements where _selecao.contains(e.elementID) { m.conjunto.append(e) }
            }
            return m
        }
        set {
            _registro.withMutation(of: self, keyPath: \.selectedMarkup) {
                var m = _markup ?? PaperMarkup(bounds: newValue.bounds)
                for id in _selecao { m.conjunto.removeElement(for: id) }
                m.conjunto.append(contentsOf: newValue.conjunto)
                _markup = m
                _selecao = Set(newValue.conjunto.ids)
            }
            delegate?.paperMarkupViewControllerDidChangeMarkup(self)
            redesenhar()
        }
    }

    public override func viewDidLayout() {
        super.viewDidLayout()
        redesenhar()
    }

    // MARK: Parte visível e ampliação

    private var _visivel: CGRect?
    /// A parte da anotação que aparece na tela, em coordenadas da anotação.
    public var contentVisibleFrame: CGRect {
        get {
            _registro.access(self, keyPath: \.contentVisibleFrame)
            if let v = _visivel { return v }
            return _markup?.bounds ?? (isViewLoaded ? view.bounds : .zero)
        }
        set { setContentVisibleFrame(newValue, animated: false) }
    }

    public func setContentVisibleFrame(_ rect: CGRect, animated: Bool) {
        var r = rect.standardized
        let largura = isViewLoaded ? view.bounds.width : 0
        if largura > 0, r.width > 0 {
            // a ampliação fica dentro do zoomRange: a parte visível cresce ou encolhe em volta do centro
            let z = Swift.min(Swift.max(largura / r.width, zoomRange.lowerBound), zoomRange.upperBound)
            let w = largura / z, h = r.height * (w / r.width)
            r = CGRect(x: r.midX - w / 2, y: r.midY - h / 2, width: w, height: h)
        }
        guard r != _visivel else { return }
        _registro.withMutation(of: self, keyPath: \.contentVisibleFrame) { _visivel = r }
        delegate?.paperMarkupViewControllerDidChangeContentVisibleFrame(self)
        redesenhar()
    }

    internal var ampliacaoAtual: CGFloat {
        let v = contentVisibleFrame
        guard isViewLoaded, v.width > 0, view.bounds.width > 0 else { return 1 }
        return view.bounds.width / v.width
    }

    internal func ampliar(para z: CGFloat) {
        let v = contentVisibleFrame
        guard isViewLoaded, z > 0, view.bounds.width > 0 else { return }
        let w = view.bounds.width / z, h = view.bounds.height / z
        setContentVisibleFrame(CGRect(x: v.midX - w / 2, y: v.midY - h / 2, width: w, height: h), animated: false)
    }

    private var _faixaDeZoom: ClosedRange<CGFloat> = 0.5...4.0
    public var zoomRange: ClosedRange<CGFloat> {
        get { _registro.access(self, keyPath: \.zoomRange); return _faixaDeZoom }
        set {
            _registro.withMutation(of: self, keyPath: \.zoomRange) { _faixaDeZoom = newValue }
            if let v = _visivel { setContentVisibleFrame(v, animated: false) }
        }
    }

    @available(macOS, introduced: 26.1, deprecated: 27.0, renamed: "scrollConfiguration.visibleScrollIndicators")
    public var showsVerticalScrollIndicator: Bool {
        get { _configuracaoDeRolagem.visibleScrollIndicators.contains(.vertical) }
        set {
            if newValue { _configuracaoDeRolagem.visibleScrollIndicators.insert(.vertical) }
            else { _configuracaoDeRolagem.visibleScrollIndicators.remove(.vertical) }
        }
    }

    @available(macOS, introduced: 26.1, deprecated: 27.0, renamed: "scrollConfiguration.visibleScrollIndicators")
    public var showsHorizontalScrollIndicator: Bool {
        get { _configuracaoDeRolagem.visibleScrollIndicators.contains(.horizontal) }
        set {
            if newValue { _configuracaoDeRolagem.visibleScrollIndicators.insert(.horizontal) }
            else { _configuracaoDeRolagem.visibleScrollIndicators.remove(.horizontal) }
        }
    }

    final public let supportedFeatureSet: FeatureSet

    // MARK: Adornos

    private var _adornos: [MarkupAdornment] = []
    public var adornments: [MarkupAdornment] {
        get { _registro.access(self, keyPath: \.adornments); return _adornos }
        set {
            _registro.withMutation(of: self, keyPath: \.adornments) { _adornos = newValue }
            redesenhar()
        }
    }

    /// O retângulo do adorno na vista (contentView), ou nil se não há adorno com esse id ou ele não cabe na anotação.
    public func adornmentFrame(for id: UUID) -> CGRect? {
        guard let a = _adornos.first(where: { $0.id == id }) else { return nil }
        return quadroDoAdorno(a)
    }

    internal func quadroDoAdorno(_ a: MarkupAdornment) -> CGRect? {
        let anotacao = _markup ?? PaperMarkup(bounds: contentVisibleFrame)
        guard let ponto = a.anchor.location(in: anotacao) else { return nil }
        var tam = CGSize(width: 48, height: 48), alinhamento = a.imageConfiguration.ancoraDeAlinhamento
        if case .simbolo(_, _, let t?) = a.imageConfiguration.conteudo { tam = t }
        if a.scalesWithZoom {
            let z = ampliacaoAtual
            tam = CGSize(width: tam.width * z, height: tam.height * z)
            alinhamento = CGPoint(x: alinhamento.x * z, y: alinhamento.y * z)
        }
        let p = paraVista(ponto)
        return CGRect(x: p.x - tam.width / 2 + alinhamento.x, y: p.y - tam.height / 2 + alinhamento.y,
                      width: tam.width, height: tam.height)
    }

    // MARK: Coordenadas e desenho

    internal func paraVista(_ p: CGPoint) -> CGPoint {
        let v = contentVisibleFrame, b = isViewLoaded ? view.bounds : v
        guard v.width > 0, v.height > 0 else { return p }
        return CGPoint(x: b.minX + (p.x - v.minX) * b.width / v.width, y: b.minY + (p.y - v.minY) * b.height / v.height)
    }

    internal func paraAnotacao(_ p: CGPoint) -> CGPoint {
        let v = contentVisibleFrame, b = isViewLoaded ? view.bounds : v
        guard b.width > 0, b.height > 0 else { return p }
        return CGPoint(x: v.minX + (p.x - b.minX) * v.width / b.width, y: v.minY + (p.y - b.minY) * v.height / b.height)
    }

    internal func redesenhar() {
        guard isViewLoaded else { return }
        view.needsDisplay = true
    }

    internal func desenhar(em ctx: CGContext, vista: CGRect) {
        guard let m = _markup else { return }
        let v = contentVisibleFrame
        if let fundo = m.backgroundColor {
            pk_setFill(ctx, fundo)
            pk_fillRect(ctx, vista)
        }
        // a parte visível ocupa a vista inteira: desenhar a área toda no retângulo correspondente
        let sx = vista.width / Swift.max(v.width, 0.0001), sy = vista.height / Swift.max(v.height, 0.0001)
        let destino = CGRect(x: vista.minX + (m.bounds.minX - v.minX) * sx, y: vista.minY + (m.bounds.minY - v.minY) * sy,
                             width: m.bounds.width * sx, height: m.bounds.height * sy)
        pkDesenhar(m, em: ctx, quadro: destino, opcoes: RenderingOptions())
        // a seleção: o renderFrame de cada elemento selecionado, com a cor de destaque
        let destaque = NSColor.controlAccent.cgColor
        for e in m.subelements where _selecao.contains(e.elementID) {
            let r = e.renderFrame
            let a = paraVista(CGPoint(x: r.minX, y: r.minY)), b = paraVista(CGPoint(x: r.maxX, y: r.maxY))
            pk_setStroke(ctx, destaque)
            pk_strokeRect(ctx, CGRect(x: a.x, y: a.y, width: b.x - a.x, height: b.y - a.y).insetBy(dx: -2, dy: -2), 1)
        }
        for a in _adornos { desenharAdorno(a, ctx) }
    }

    private func desenharAdorno(_ a: MarkupAdornment, _ ctx: CGContext) {
        guard let q = quadroDoAdorno(a) else { return }
        switch a.imageConfiguration.conteudo {
        case .simbolo(let nome, let cor, _):
            if let img = NSImage(systemSymbolName: nome as NSString, accessibilityDescription: nil)?
                .cgImage(forProposedRect: nil, context: nil, hints: nil) {
                ctx.draw(img, in: q)
            } else {
                let p = CGMutablePath()
                p.addEllipse(in: q.insetBy(dx: q.width * 0.25, dy: q.height * 0.25))
                pk_addPath(ctx, p)
                pk_setFill(ctx, CGColor(srgbRed: cor[0], green: cor[1], blue: cor[2], alpha: cor[3]))
                ctx.fillPath(using: .winding)
            }
        case .imagem(let png, _):
            if let fonte = pk_CGImageSourceCreateWithData(png as CFData, nil),
               let img = pk_CGImageSourceCreateImageAtIndex(fonte, 0, nil) {
                ctx.draw(img, in: q)
            }
        }
    }

    // MARK: Interação (chamada pela tela)

    private var arrasto: (inicio: CGPoint, ultimo: CGPoint, adorno: UUID?, moveu: Bool)?

    internal func pressionou(em pVista: CGPoint) {
        if let a = _adornos.last(where: { quadroDoAdorno($0)?.contains(pVista) == true }) {
            arrasto = (pVista, pVista, a.id, false)
            return
        }
        let p = paraAnotacao(pVista)
        if indirectPointerTouchMode == .drawing && isEditable && supportedFeatureSet.contains(.drawing) {
            delegate?.paperMarkupViewControllerDidBeginDrawing(self)
            arrasto = nil
            return
        }
        let alvo = _markup?.subelements.last { e in
            e.allowedInteractions.contains(.select) && e.renderFrame.contains(p)
        }
        selection = alvo.map { [$0.elementID] } ?? []
        arrasto = (p, p, nil, false)
    }

    internal func arrastou(para pVista: CGPoint) {
        guard var a = arrasto else { return }
        if let id = a.adorno {
            guard let i = _adornos.firstIndex(where: { $0.id == id }), _adornos[i].dragRegion == .canvas else { return }
            let proposta = MarkupAdornment.Anchor.canvas(location: paraAnotacao(pVista))
            if let d = delegate {
                guard let aceita = d.paperMarkupViewController(self, willUpdateAdornmentWithID: id, toProposedAnchor: proposta)
                else { return }
                _adornos[i].anchor = aceita
            } else {
                _adornos[i].anchor = proposta
            }
            a.moveu = true
            arrasto = a
            redesenhar()
            return
        }
        let p = paraAnotacao(pVista)
        guard isEditable, var m = _markup, !_selecao.isEmpty else { return }
        let t = CGAffineTransform(translationX: p.x - a.ultimo.x, y: p.y - a.ultimo.y)
        for id in _selecao {
            guard var e = m.conjunto[id], e.allowedInteractions.contains(.move) else { continue }
            e.applyTransform(t)
            m.conjunto[id] = e
        }
        _registro.withMutation(of: self, keyPath: \.markup) { _markup = m }
        a.ultimo = p
        a.moveu = true
        arrasto = a
        redesenhar()
    }

    internal func soltou(em pVista: CGPoint) {
        guard let a = arrasto else { return }
        arrasto = nil
        if let id = a.adorno {
            if a.moveu, let ad = _adornos.first(where: { $0.id == id }) {
                delegate?.paperMarkupViewController(self, didUpdateAdornmentWithID: id, toAnchor: ad.anchor)
            } else if !a.moveu {
                delegate?.paperMarkupViewController(self, didTapAdornmentWithID: id)
            }
            return
        }
        if a.moveu { delegate?.paperMarkupViewControllerDidChangeMarkup(self) }
    }

    internal func inserir(_ elemento: any Markup) {
        var m = _markup ?? PaperMarkup(bounds: contentVisibleFrame)
        m.conjunto.append(elemento)
        _registro.withMutation(of: self, keyPath: \.markup) { _markup = m }
        selection = [elemento.elementID]
        delegate?.paperMarkupViewControllerDidChangeMarkup(self)
        redesenhar()
    }
}

@available(macOS 26.0, *)
extension PaperMarkupViewController: MarkupToolbarViewController.Delegate {
    public func markupToolbarViewController(_ markupToolbarViewController: MarkupToolbarViewController,
                                            insertNewShape type: ShapeConfiguration.Shape) {
        guard isEditable, supportedFeatureSet.shapes.contains(type) else { return }
        let q = suggestedFrameForInserting(contentInFrame: CGRect(x: 0, y: 0, width: 120, height: 120))
        let cor = NSColor.controlAccent.cgColor
        inserir(ShapeMarkup(configuration: ShapeConfiguration(type: type, fillColor: nil, strokeColor: cor, lineWidth: 2), frame: q))
    }

    public func markupToolbarViewControllerInsertNewTextbox(_ markupToolbarViewController: MarkupToolbarViewController) {
        guard isEditable, supportedFeatureSet.contains(.text) else { return }
        let q = suggestedFrameForInserting(contentInFrame: CGRect(x: 0, y: 0, width: 200, height: 40))
        inserir(ShapeMarkup(shape: .rectangle, frame: q, lineWidth: 0, attributedText: AttributedString("Texto")))
    }

    public func markupToolbarViewController(_ markupToolbarViewController: MarkupToolbarViewController,
                                            insertNewLineWithStartMarker lineStartMarker: Bool, endMarker lineEndMarker: Bool) {
        guard isEditable, supportedFeatureSet.shapes.contains(.line) else { return }
        let q = suggestedFrameForInserting(contentInFrame: CGRect(x: 0, y: 0, width: 160, height: 80))
        let cor = NSColor.controlAccent.cgColor
        inserir(ShapeMarkup(shape: .line(start: CGPoint(x: 0, y: 1), end: CGPoint(x: 1, y: 0)), frame: q,
                            strokeColor: cor, lineWidth: 2,
                            startLineMarker: lineStartMarker ? .arrow : .none, endLineMarker: lineEndMarker ? .arrow : .none))
    }

    public func markupToolbarViewController(_ markupToolbarViewController: MarkupToolbarViewController,
                                            insertNewContents toInsert: PaperMarkup) {
        guard isEditable else { return }
        var novo = toInsert
        novo.removeContentUnsupported(by: supportedFeatureSet)
        var m = markup ?? PaperMarkup(bounds: novo.bounds)
        m.append(contentsOf: novo)
        _registro.withMutation(of: self, keyPath: \.markup) { _markup = m }
        selection = Set(novo.subelements.ids)
        delegate?.paperMarkupViewControllerDidChangeMarkup(self)
        redesenhar()
    }

    public func markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(_ toolbar: MarkupToolbarViewController) {
        indirectPointerTouchMode = toolbar.selectedIndirectPointerTouchMode
    }

    /// A ferramenta de desenho é do PencilKit: sem ele, não há o que copiar da barra.
    public func markupToolbarViewControllerSelectedDrawingToolChanged(_ toolbar: MarkupToolbarViewController) {
        if indirectPointerTouchMode != .drawing { indirectPointerTouchMode = .drawing }
    }
}

@available(macOS 26.0, *)
extension PaperMarkupViewController.Delegate {
    public func paperMarkupViewControllerDidChangeMarkup(_ paperMarkupViewController: PaperMarkupViewController) {}
    public func paperMarkupViewControllerDidBeginDrawing(_ paperMarkupViewController: PaperMarkupViewController) {}
    public func paperMarkupViewControllerDidChangeSelection(_ paperMarkupViewController: PaperMarkupViewController) {}
    public func paperMarkupViewControllerDidChangeContentVisibleFrame(_ paperMarkupViewController: PaperMarkupViewController) {}
}

extension PaperMarkupViewController.Delegate {
    public func paperMarkupViewController(_ paperMarkupViewController: PaperMarkupViewController, didTapAdornmentWithID id: UUID) {}

    /// Sem implementação do delegado, a âncora proposta é aceita.
    public func paperMarkupViewController(_ paperMarkupViewController: PaperMarkupViewController,
                                          willUpdateAdornmentWithID id: UUID,
                                          toProposedAnchor proposedAnchor: MarkupAdornment.Anchor) -> MarkupAdornment.Anchor? {
        proposedAnchor
    }

    public func paperMarkupViewController(_ paperMarkupViewController: PaperMarkupViewController,
                                          didUpdateAdornmentWithID id: UUID, toAnchor anchor: MarkupAdornment.Anchor) {}
}

@available(macOS 26.0, *)
extension PaperMarkupViewController: Observation.Observable {}

extension PaperMarkupViewController.ScrollConfiguration: Observation.Observable {}

extension PaperMarkupViewController {
    @available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
    public enum TouchMode: Hashable, Sendable {
        case selection
        case drawing
    }
}

extension PaperMarkupViewController.ScrollConfiguration {
    public struct Axis: OptionSet {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let horizontal = Axis(rawValue: 1 << 0)
        public static let vertical = Axis(rawValue: 1 << 1)
        public static let both: Axis = [.horizontal, .vertical]
    }
}

// MARK: - A vista que desenha a anotação

internal final class PKTelaDaAnotacao: NSView {
    weak var controlador: PaperMarkupViewController?

    override func draw(_ dirtyRect: CGRect) {
        guard let ctx = NSGraphicsContext.current?.cgContext else { return }
        MainActor.assumeIsolated { controlador?.desenhar(em: ctx, vista: bounds) }
    }

    override var acceptsFirstResponder: Bool { true }

    private func ponto(_ e: NSEvent) -> CGPoint { convert(e.locationInWindow, from: nil) }

    override func mouseDown(with event: NSEvent) {
        let p = ponto(event)
        MainActor.assumeIsolated { controlador?.pressionou(em: p) }
    }

    override func mouseDragged(with event: NSEvent) {
        let p = ponto(event)
        MainActor.assumeIsolated { controlador?.arrastou(para: p) }
    }

    override func mouseUp(with event: NSEvent) {
        let p = ponto(event)
        MainActor.assumeIsolated { controlador?.soltou(em: p) }
    }
}

// MARK: - MarkupToolbarViewController

@objc @available(macOS 26.0, *)
@MainActor public class MarkupToolbarViewController: NSViewController {
    internal let _registro = ObservationRegistrar()

    public weak var delegate: (any MarkupToolbarViewController.Delegate)? {
        get { _registro.access(self, keyPath: \.delegate); return _delegado }
        set { _registro.withMutation(of: self, keyPath: \.delegate) { _delegado = newValue } }
    }
    private weak var _delegado: (any MarkupToolbarViewController.Delegate)?

    private var _modos: [PaperMarkupViewController.TouchMode] = [.selection, .drawing]
    public var indirectPointerTouchModes: [PaperMarkupViewController.TouchMode] {
        get { _registro.access(self, keyPath: \.indirectPointerTouchModes); return _modos }
        set {
            _registro.withMutation(of: self, keyPath: \.indirectPointerTouchModes) { _modos = newValue }
            if let primeiro = newValue.first, !newValue.contains(_modoEscolhido) { selectedIndirectPointerTouchMode = primeiro }
            if isViewLoaded { montarBotoes() }
        }
    }

    private var _modoEscolhido: PaperMarkupViewController.TouchMode = .selection
    public var selectedIndirectPointerTouchMode: PaperMarkupViewController.TouchMode {
        get { _registro.access(self, keyPath: \.selectedIndirectPointerTouchMode); return _modoEscolhido }
        set {
            guard newValue != _modoEscolhido else { return }
            _registro.withMutation(of: self, keyPath: \.selectedIndirectPointerTouchMode) { _modoEscolhido = newValue }
            delegate?.markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(self)
        }
    }

    final public let supportedFeatureSet: FeatureSet

    public init(supportedFeatureSet: FeatureSet) {
        self.supportedFeatureSet = supportedFeatureSet
        super.init(nibName: nil, bundle: nil)
    }

    /// Como no PaperMarkupViewController: a assinatura do SDK com String e o override ObjC com NSString.
    @_disfavoredOverload
    public init(nibName nibNameOrNil: String?, bundle nibBundleOrNil: Bundle?) {
        self.supportedFeatureSet = .latest
        super.init(nibName: nibNameOrNil.map { $0 as NSString }, bundle: nibBundleOrNil)
    }

    public override init(nibName nibNameOrNil: NSString?, bundle nibBundleOrNil: Bundle?) {
        self.supportedFeatureSet = .latest
        super.init(nibName: nibNameOrNil, bundle: nibBundleOrNil)
    }

    public required override init?(coder: NSCoder) {
        self.supportedFeatureSet = .latest
        super.init(coder: coder)
    }

    public override func loadView() {
        view = NSStackView(views: [])
    }

    public override func viewDidLoad() {
        super.viewDidLoad()
        montarBotoes()
    }

    // as ações dos botões: a etiqueta (tag) diz qual
    private static let etiquetaTexto = 100, etiquetaLinha = 101, etiquetaSeta = 102, etiquetaModo = 200

    private func montarBotoes() {
        guard let pilha = view as? NSStackView else { return }
        let nomes: [ShapeConfiguration.Shape: String] = [
            .rectangle: "Retângulo", .roundedRectangle: "Retângulo arredondado", .ellipse: "Elipse", .line: "Linha",
            .chatBubble: "Balão", .regularPolygon: "Polígono", .star: "Estrela", .arrowShape: "Seta",
        ]
        for (i, forma) in ShapeConfiguration.Shape.allCases.enumerated()
        where forma != .line && supportedFeatureSet.shapes.contains(forma) {
            let b = NSButton(title: (nomes[forma] ?? "\(forma)") as NSString, target: self, action: #selector(tocouBotao(_:)))
            b.tag = i
            pilha.addArrangedSubview(b)
        }
        if supportedFeatureSet.shapes.contains(.line) {
            let l = NSButton(title: "Linha" as NSString, target: self, action: #selector(tocouBotao(_:)))
            l.tag = Self.etiquetaLinha
            pilha.addArrangedSubview(l)
            if !supportedFeatureSet.lineMarkerPositions.isDisjoint(with: [.single, .double]) {
                let s = NSButton(title: "Linha com seta" as NSString, target: self, action: #selector(tocouBotao(_:)))
                s.tag = Self.etiquetaSeta
                pilha.addArrangedSubview(s)
            }
        }
        if supportedFeatureSet.contains(.text) {
            let t = NSButton(title: "Texto" as NSString, target: self, action: #selector(tocouBotao(_:)))
            t.tag = Self.etiquetaTexto
            pilha.addArrangedSubview(t)
        }
        for (i, modo) in _modos.enumerated() {
            let m = NSButton(title: (modo == .selection ? "Selecionar" : "Desenhar") as NSString, target: self, action: #selector(tocouBotao(_:)))
            m.tag = Self.etiquetaModo + i
            pilha.addArrangedSubview(m)
        }
    }

    @objc private func tocouBotao(_ remetente: NSButton) {
        let t = remetente.tag
        let formas = ShapeConfiguration.Shape.allCases
        switch t {
        case Self.etiquetaTexto: delegate?.markupToolbarViewControllerInsertNewTextbox(self)
        case Self.etiquetaLinha:
            delegate?.markupToolbarViewController(self, insertNewLineWithStartMarker: false, endMarker: false)
        case Self.etiquetaSeta:
            delegate?.markupToolbarViewController(self, insertNewLineWithStartMarker: false, endMarker: true)
        case Self.etiquetaModo..<(Self.etiquetaModo + _modos.count):
            selectedIndirectPointerTouchMode = _modos[t - Self.etiquetaModo]
        case 0..<formas.count: delegate?.markupToolbarViewController(self, insertNewShape: formas[t])
        default: break
        }
    }
}

@available(macOS 26.0, *)
extension MarkupToolbarViewController: Observation.Observable {}

extension MarkupToolbarViewController {
    @available(macOS 26.0, macCatalyst 26.0, *)
    public protocol Delegate: AnyObject {
        func markupToolbarViewController(_ markupToolbarViewController: MarkupToolbarViewController,
                                         insertNewShape type: ShapeConfiguration.Shape)
        func markupToolbarViewControllerInsertNewTextbox(_ markupToolbarViewController: MarkupToolbarViewController)
        func markupToolbarViewController(_ markupToolbarViewController: MarkupToolbarViewController,
                                         insertNewLineWithStartMarker lineStartMarker: Bool, endMarker lineEndMarker: Bool)
        func markupToolbarViewController(_ markupToolbarViewController: MarkupToolbarViewController,
                                         insertNewContents toInsert: PaperMarkup)
        func markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(_ toolbar: MarkupToolbarViewController)
        func markupToolbarViewControllerSelectedDrawingToolChanged(_ toolbar: MarkupToolbarViewController)
    }
}

extension MarkupToolbarViewController.Delegate {
    public func markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(_ toolbar: MarkupToolbarViewController) {}
    public func markupToolbarViewControllerSelectedDrawingToolChanged(_ toolbar: MarkupToolbarViewController) {}
}
