// mOS — TipKit.framework: as dicas para apps de AppKit. TipNSView é a dica embutida numa NSView; TipNSPopover é a
// dica num NSPopover. As duas desenham a mesma TipView do SwiftUI dentro de um NSHostingView, com a aparência das
// propriedades (fundo, cantos, imagem, estilo).

public import Foundation
public import OpenSwiftUI
public import AppKit
public import CoreGraphics

/// abre o existencial para o AnyShapeStyle
func _mosEstiloQualquer<S: ShapeStyle>(_ s: S) -> AnyShapeStyle { AnyShapeStyle(s) }

/// a TipView com a aparência pedida pelas propriedades de TipNSView/TipNSPopover
@MainActor
func _mosRaizTipAppKit(tip: AnyTip, arrowEdge: Edge?, emPopover: Bool, fundo: AnyShapeStyle, raio: CGFloat,
                       tamanhoImagem: CGSize, estiloImagem: (any ShapeStyle)?, estilo: any TipViewStyle,
                       acao: @escaping @MainActor @Sendable (Tips.Action) -> Void) -> AnyView {
    var v = TipView<AnyTip>(tip: tip, arrowEdge: arrowEdge, isPresented: nil, anchorID: nil, action: acao)
    if emPopover { v = v.noPopover() }
    let caixa = _mosCaixaEstilo(estilo)
    let img = estiloImagem.map { _mosEstiloQualquer($0) }
    return AnyView(v.transformEnvironment(\._mosTipAparencia) { ap in
        ap.fundo = fundo
        ap.raio = raio
        ap.tamanhoImagem = tamanhoImagem
        if let img { ap.estiloImagem = [img] }
        ap.estilo = caixa
    })
}

/// Uma dica embutida numa hierarquia de NSView.
@objc @MainActor @preconcurrency
public final class TipNSView: NSView {
    let tip: AnyTip
    let arrowEdge: Edge?
    let acao: @MainActor @Sendable (Tips.Action) -> Void
    private var host: NSHostingView<AnyView>?

    @MainActor @preconcurrency public final var backgroundStyle: any ShapeStyle = Color.gray.opacity(0.14) {
        didSet { atualizar() }
    }
    /// se não for nil, vale no lugar de backgroundStyle
    @MainActor @preconcurrency public final var backgroundColor: NSColor? {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var cornerRadius: CGFloat = 12 {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var imageSize: CGSize = CGSize(width: 32, height: 32) {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var imageStyle: (any ShapeStyle)? {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var viewStyle: any TipViewStyle = _MOSEstiloPadraoTip() {
        didSet { atualizar() }
    }

    @preconcurrency @MainActor
    public init(_ tip: any Tip, arrowEdge: Edge? = nil,
                actionHandler: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) {
        self.tip = AnyTip(tip)
        self.arrowEdge = arrowEdge
        acao = actionHandler
        super.init(frame: CGRect(x: 0, y: 0, width: 320, height: 90))
        montar()
    }

    @_disfavoredOverload @preconcurrency @MainActor
    public init(_ tip: some Tip, arrowEdge: Edge? = nil,
                actionHandler: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) {
        self.tip = AnyTip(tip)
        self.arrowEdge = arrowEdge
        acao = actionHandler
        super.init(frame: CGRect(x: 0, y: 0, width: 320, height: 90))
        montar()
    }

    private func montar() {
        let h = NSHostingView(rootView: raiz())
        host = h
        addSubview(h)
        let t = h.fittingSize
        if t.width > 0, t.height > 0 { setFrameSize(t) } else { h.setFrameSize(frame.size) }
    }

    /// Uma TipNSView não sai de um nib: ela precisa da dica.
    @MainActor @preconcurrency @objc public required override dynamic init?(coder: NSCoder) {
        return nil
    }

    func raiz() -> AnyView {
        let fundo = backgroundColor.map { AnyShapeStyle(Color(nsColor: $0)) } ?? _mosEstiloQualquer(backgroundStyle)
        return _mosRaizTipAppKit(tip: tip, arrowEdge: arrowEdge, emPopover: false, fundo: fundo, raio: cornerRadius,
                                 tamanhoImagem: imageSize, estiloImagem: imageStyle, estilo: viewStyle, acao: acao)
    }

    func atualizar() {
        host?.rootView = raiz()
        needsDisplay = true
    }

    public override func setFrameSize(_ newSize: NSSize) {
        super.setFrameSize(newSize)
        host?.setFrameSize(newSize)
    }

    /// Antes de desenhar: some se a dica não está disponível e acompanha o tamanho da view.
    @MainActor @preconcurrency @objc public final override func viewWillDraw() {
        isHidden = tip.status != .available
        host?.setFrameSize(frame.size)
    }
}

/// Uma dica num NSPopover.
@objc @MainActor @preconcurrency
public final class TipNSPopover: NSPopover {
    let tip: AnyTip
    let acao: @MainActor @Sendable (Tips.Action) -> Void
    private weak var delegado: (any NSPopoverDelegate)?
    private var host: NSHostingView<AnyView>?
    private var tamanho: NSSize = .zero
    private var vigia: Task<Void, Never>?

    @MainActor @preconcurrency public final var backgroundStyle: any ShapeStyle = Color.clear {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var backgroundColor: NSColor? {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var cornerRadius: CGFloat = 12 {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var imageSize: CGSize = CGSize(width: 32, height: 32) {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var imageStyle: (any ShapeStyle)? {
        didSet { atualizar() }
    }
    @MainActor @preconcurrency public final var viewStyle: any TipViewStyle = _MOSEstiloPadraoTip() {
        didSet { atualizar() }
    }

    /// O tamanho do conteúdo do popover (a view da dica). Zero: o tamanho que a dica pede.
    @MainActor @preconcurrency @objc public final override var contentSize: NSSize {
        get { tamanho }
        set {
            tamanho = newValue
            if newValue.width > 0, newValue.height > 0 { host?.setFrameSize(newValue) }
        }
    }

    @preconcurrency @MainActor
    public required init(_ tip: any Tip, delegate: (any NSPopoverDelegate)? = nil,
                         actionHandler: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) {
        self.tip = AnyTip(tip)
        acao = actionHandler
        delegado = delegate
        super.init()
        montar()
    }

    @_disfavoredOverload @preconcurrency @MainActor
    public required init(_ tip: some Tip, delegate: (any NSPopoverDelegate)? = nil,
                         actionHandler: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) {
        self.tip = AnyTip(tip)
        acao = actionHandler
        delegado = delegate
        super.init()
        montar()
    }

    /// Um TipNSPopover não sai de um nib: ele precisa da dica.
    @MainActor @preconcurrency @objc public required dynamic init?(coder: NSCoder) {
        return nil
    }

    deinit {
        vigia?.cancel()
    }

    private func montar() {
        behavior = .transient
        let h = NSHostingView(rootView: raiz())
        host = h
        contentView = h
        // a dica foi invalidada (ação, fechar, limites): o popover fecha
        let t = tip
        vigia = Task { @MainActor [weak self] in
            for await s in t.statusUpdates where s != .available {
                if let self, self.isShown { self.close() }
            }
        }
    }

    func raiz() -> AnyView {
        let fundo = backgroundColor.map { AnyShapeStyle(Color(nsColor: $0)) } ?? _mosEstiloQualquer(backgroundStyle)
        return _mosRaizTipAppKit(tip: tip, arrowEdge: nil, emPopover: true, fundo: fundo, raio: cornerRadius,
                                 tamanhoImagem: imageSize, estiloImagem: imageStyle, estilo: viewStyle, acao: acao)
    }

    func atualizar() {
        host?.rootView = raiz()
    }

    /// Antes de abrir: refaz a dica e acerta o tamanho do conteúdo.
    @objc @MainActor @preconcurrency public final func popoverWillShow(_ notification: Notification) {
        atualizar()
        guard let host else { return }
        if tamanho.width > 0, tamanho.height > 0 {
            host.setFrameSize(tamanho)
        } else {
            let t = host.fittingSize
            host.setFrameSize(t.width > 0 && t.height > 0 ? t : CGSize(width: 300, height: 90))
        }
    }

    public override func show(relativeTo positioningRect: NSRect, of positioningView: NSView, preferredEdge: NSRectEdge) {
        popoverWillShow(Notification(name: Notification.Name("NSPopoverWillShowNotification"), object: self))
        super.show(relativeTo: positioningRect, of: positioningView, preferredEdge: preferredEdge)
    }
}
