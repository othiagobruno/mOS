// mOS — NSHostingView e NSHostingController do SwiftUI.framework (variante com interop ObjC, docs/swift-objc-runtime.md,
// fase 6). Subclasses Swift de verdade do NSView/NSViewController do AppKit do mOS (userland/libsystem/appkit.c), com os
// nomes mangled da Apple ($s7SwiftUI13NSHostingViewC04rootD0ACyxGx_tcfc...). Por dentro reaproveitam o host da variante
// nativa (OpenSwiftUIMOS/App/MOSApp.swift): o grafo de views roda num StdoutRendererHost, a DisplayList chega por
// _mosDisplayListSink e é desenhada por MOSDisplayListDrawing num canvas do libSystem (mos_canvas, MOSBridge), que fica
// como subview do NSHostingView; a entrada do canvas segue para o grafo por MOSEvents.swift. Um timer (~60 Hz) só para
// todos os hosts vivos.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
import Foundation
@_spi(ForOpenSwiftUIOnly)
@_spi(StdoutRenderer)
import OpenSwiftUICore
import MOSBridge

/// O que não depende do tipo do conteúdo: canvas, host, última DisplayList, eventos.
final class _MOSHostingState {
    var canvas: UnsafeMutableRawPointer?
    var host: AnyObject?
    var render: (() -> Void)?
    var lastList: DisplayList?
    var size = CGSize(width: 0, height: 0)
    var eventHost: MOSEventHost?
    var eventRouter: MOSEventRouter?
    /// cria o host para um tamanho (o conteúdo vai com .frame(width:height:), como no MOSApp)
    var makeHost: ((CGSize) -> Void)?

    nonisolated(unsafe) static var live: [ObjectIdentifier: _MOSHostingState] = [:]
    nonisolated(unsafe) static var timer: UnsafeMutableRawPointer?
    /// o NSHostingView cujo grafo está sendo atualizado agora (as NSViewRepresentable viram subviews dele)
    nonisolated(unsafe) static var renderingView: NSView?
    weak var view: NSView?

    func attach(to view: AnyObject) {
        self.view = view as? NSView
        let me = Unmanaged.passUnretained(self).toOpaque()
        let cv = mos_canvas({ ctx, _, _ in
            guard let ctx else { return }
            let state = Unmanaged<_MOSHostingState>.fromOpaque(ctx).takeUnretainedValue()
            if let list = state.lastList { MOSDisplayListDrawing.draw(list) }
        }, me)!
        mos_add_subview(Unmanaged.passUnretained(view).toOpaque(), cv)
        canvas = cv
        _MOSHostingState.live[ObjectIdentifier(self)] = self
        if _MOSHostingState.timer == nil {
            _MOSHostingState.timer = mos_timer(0.016, { _ in
                for state in _MOSHostingState.live.values { state.renderNow() }
            }, nil)
        }
    }

    func detach() { _MOSHostingState.live[ObjectIdentifier(self)] = nil }

    static func renderAll() {
        for state in live.values { state.renderNow() }
    }

    func resize(_ s: CGSize) {
        guard s.width > 0, s.height > 0 else { return }
        if let canvas { mos_set_frame(canvas, 0, 0, Double(s.width), Double(s.height)) }
        if host == nil || abs(s.width - size.width) > 0.5 || abs(s.height - size.height) > 0.5 {
            size = s
            withRenderingView { makeHost?(s) }
        }
        renderNow()
    }

    /// renderiza este host: a DisplayList do StdoutRenderer vem pelo sink global, que aponta para este estado
    func renderNow() {
        guard let render else { return }
        _mosDisplayListSink = { [weak self] list, _ in
            guard let self else { return }
            self.lastList = list
            if let c = self.canvas { mos_set_needs_display(c) }
        }
        withRenderingView { render() }
    }

    func withRenderingView(_ body: () -> Void) {
        let old = _MOSHostingState.renderingView
        _MOSHostingState.renderingView = view
        defer { _MOSHostingState.renderingView = old }
        body()
    }

    func install<Content: View>(host: StdoutRendererHost<Content>) {
        self.host = host
        render = { [weak host] in host?.renderOnce() }
        let eventHost = MOSEventHost(host: host)
        let router = MOSEventRouter(eventHost: eventHost)
        let redraw: () -> Void = { [weak self] in if let c = self?.canvas { mos_set_needs_display(c) } }
        eventHost.needsDisplay = redraw
        router.needsDisplay = redraw
        host.mosRequestUpdate = { _ in redraw() }
        host.mosInterfaceProvider = { [weak eventHost] type in
            guard let eventHost else { return nil }
            if type == (any EventGraphHost).self { return eventHost as any EventGraphHost }
            return nil
        }
        self.eventHost = eventHost
        eventRouter = router
        if let canvas { mosAttachEvents(canvas: canvas, router: router) }
    }
}

/// Uma view do AppKit que mostra uma hierarquia de views do SwiftUI.
@available(macOS 10.15, *)
open class NSHostingView<Content>: NSView, NSUserInterfaceValidations, NSDraggingSource where Content: View {
    private let _mosState = _MOSHostingState()
    private var _rootView: Content
    /// atualiza o host já criado: tamanho novo e raiz nova, sem recriar o grafo
    private var _mosUpdateHost: ((CGSize) -> Void)?

    /// A raiz da hierarquia de views do SwiftUI. Trocar a raiz atualiza o grafo existente (o estado fica).
    public var rootView: Content {
        get { _rootView }
        set {
            _rootView = newValue
            if _mosState.size.width > 0 { _mosState.withRenderingView { _mosState.makeHost?(_mosState.size) }; _mosState.renderNow() }
        }
    }

    public required init(rootView: Content) {
        _rootView = rootView
        super.init(frame: CGRect(x: 0, y: 0, width: 0, height: 0))
        _mosInstalarVistaDaGravacao()   // Image(size:renderer:) do Core desenha com as views do Canvas
        _mosSetUp()
    }

    /// Criado por um nib/storyboard com a raiz dada (como na Apple). O mOS não lê estado da NSView do arquivo:
    /// a view nasce com quadro vazio e ganha o tamanho pelo layout de quem a contém.
    public init?(coder: NSCoder, rootView: Content) {
        _rootView = rootView
        super.init(frame: CGRect(x: 0, y: 0, width: 0, height: 0))
        _mosSetUp()
    }

    public required override init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    deinit { _mosState.detach() }

    private func _mosSetUp() {
        _mosState.makeHost = { [unowned self] size in
            Update.dispatchImmediately(reason: nil) {
                if let update = self._mosUpdateHost { update(size); return }
                var options = _RendererConfiguration.StdoutOptions()
                options.surface = size
                let host = StdoutRendererHost(rootView: self._rootView.environment(\._mosContainerSize, size).frame(width: size.width, height: size.height),
                                              environment: EnvironmentValues(), options: options)
                self._mosUpdateHost = { [unowned self, unowned host] s in
                    host.mosSetSurface(s)
                    host.mosSetRootView(self._rootView.environment(\._mosContainerSize, s).frame(width: s.width, height: s.height))
                }
                self._mosState.install(host: host)
            }
        }
        _mosState.attach(to: self)
        register(forDraggedTypes: _MOSPasteboardArrasto.tiposRegistrados)
    }

    // MARK: membros públicos do NSHostingView do SDK

    /// A configuração do renderizador. O mOS desenha sempre pelo mesmo caminho; o valor fica guardado para quem o ler.
    @available(macOS 11.0, *)
    public final var _rendererConfiguration = _RendererConfiguration()
    /// O objeto do renderizador da Apple (a camada do RenderBox); o mOS não tem um.
    @available(macOS 11.0, *)
    public final var _rendererObject: AnyObject? { nil }

    /// O centro vertical da primeira linha de texto, para alinhar com outras views; nil enquanto o mOS não o mede.
    open var firstTextLineCenter: CGFloat? { nil }

    /// Habilita os itens de menu e da barra (NSUserInterfaceValidations): o mOS não liga os Commands do SwiftUI à
    /// validação, então um item que chega até aqui fica habilitado se a view responde à ação.
    @objc public func validateUserInterfaceItem(_ item: any NSValidatedUserInterfaceItem) -> Bool {
        guard let acao = item.action else { return true }
        return responds(to: acao)
    }

    // fonte de arrasto (NSDraggingSource), como a _MOSFonteArrasto de MOSDragDrop.swift: tudo dentro do app,
    // copiar e mover para fora
    @objc public func draggingSession(_ session: NSDraggingSession, sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation {
        context == .withinApplication ? .every : [.copy, .move]
    }
    @objc public func draggingSession(_ session: NSDraggingSession, willBeginAt screenPoint: NSPoint) {}
    @objc public func draggingSession(_ session: NSDraggingSession, movedTo screenPoint: NSPoint) {}
    @objc public func draggingSession(_ session: NSDraggingSession, endedAt screenPoint: NSPoint, operation: NSDragOperation) {
        _MOSHostingState.renderAll()
    }

    /// Desenha de novo agora (os testes de desempenho da Apple chamam com o intervalo de um quadro).
    public func _renderForTest(interval: Double) { _mosState.renderNow() }
    public func _renderAsyncForTest(interval: Double) -> Bool { _mosState.renderNow(); return true }
    /// Os dados de depuração da árvore de views; o mOS não os coleta.
    public final func _viewDebugData() -> [_ViewDebug.Data] { [] }

    /// Invertida como no SwiftUI da Apple (origem no topo). O setter existe porque o SDK o declara; o mOS guarda o valor.
    private var _mosInvertida = true
    open override var isFlipped: Bool {
        get { _mosInvertida }
        set { _mosInvertida = newValue }
    }

    // destino de arrasto (NSDraggingDestination): os alvos são as views com onDrop/dropDestination
    // (MOSDragDrop.swift); o ponto vai para as coordenadas desta view, que são as `.global` do grafo

    private func _mosPonto(_ info: NSDraggingInfo) -> CGPoint { convert(info.draggingLocation, from: nil) }

    @objc(draggingEntered:)
    open func draggingEntered(_ sender: NSDraggingInfo) -> NSDragOperation {
        _MOSSoltar.moveu(sender, em: _mosPonto(sender))
    }

    @objc(draggingUpdated:)
    open func draggingUpdated(_ sender: NSDraggingInfo) -> NSDragOperation {
        _MOSSoltar.moveu(sender, em: _mosPonto(sender))
    }

    @objc(draggingExited:)
    open func draggingExited(_ sender: NSDraggingInfo?) {
        _MOSSoltar.saiu(sender, em: sender.map { _mosPonto($0) } ?? .zero)
    }

    @objc(performDragOperation:)
    open func performDragOperation(_ sender: NSDraggingInfo) -> Bool {
        _MOSSoltar.solta(sender, em: _mosPonto(sender))
    }

    open override func setFrameSize(_ newSize: NSSize) {
        super.setFrameSize(newSize)
        _mosState.resize(newSize)
    }

    open override func layout() {
        super.layout()
        let s = frame.size
        if abs(s.width - _mosState.size.width) > 0.5 || abs(s.height - _mosState.size.height) > 0.5 {
            _mosState.resize(s)
        }
    }

    /// Mede a última DisplayList no tamanho proposto e devolve a união dos itens.
    /// O tamanho que o conteúdo pede para a proposta, pelo layout do grafo, como o sizeThatFits do SwiftUI. O host
    /// que desenha tem a raiz com .frame(width:height:) do tamanho da view e não serve para isso: a medida usa um
    /// host à parte, com a raiz sem o frame, que só faz layout (não desenha). O @State desse host é o inicial.
    func mosSizeThatFits(_ size: CGSize) -> CGSize {
        let grande: CGFloat = 2777777
        let w: CGFloat? = (size.width <= 0 || size.width >= grande || !size.width.isFinite) ? nil : size.width
        let h: CGFloat? = (size.height <= 0 || size.height >= grande || !size.height.isFinite) ? nil : size.height
        return mosTamanhoIdeal(_ProposedSize(width: w, height: h))
    }

    private var _mosMedidor: StdoutRendererHost<Content>?

    func mosTamanhoIdeal(_ proposta: _ProposedSize) -> CGSize {
        var r = CGSize.zero
        Update.dispatchImmediately(reason: nil) {
            let host: StdoutRendererHost<Content>
            if let m = self._mosMedidor {
                host = m
                host.mosSetRootView(self._rootView)
            } else {
                var options = _RendererConfiguration.StdoutOptions()
                options.surface = CGSize(width: 1, height: 1)
                host = StdoutRendererHost(rootView: self._rootView, environment: EnvironmentValues(), options: options)
                self._mosMedidor = host
            }
            r = host.sizeThatFits(proposta)
        }
        return r
    }

    /// O tamanho ideal do conteúdo (proposta não especificada), como no macOS. O intrinsicContentSize continua sem
    /// métrica: as janelas do mOS se ajustam pelo quadro do conteúdo, não pelo tamanho intrínseco do NSHostingView.
    open override var fittingSize: NSSize {
        get { mosTamanhoIdeal(.unspecified) }
        set {}
    }

    open override var intrinsicContentSize: NSSize { NSSize(width: -1, height: -1) }   // NSView.noIntrinsicMetric

    /// Quais tamanhos do conteúdo o hosting reflete na view (o mOS usa o tamanho do conteúdo pelo sizeThatFits).
    @available(macOS 13.0, *)
    public var sizingOptions: NSHostingSizingOptions = .standardBounds

    /// As regiões de área segura que o conteúdo respeita (o mOS guarda o valor; a janela não tem área insegura).
    @available(macOS 13.3, *)
    public var safeAreaRegions: SafeAreaRegions = .all

    /// O que a cena do SwiftUI passa para a janela do AppKit (título, barra de ferramentas). O mOS guarda o valor; o
    /// título vem do navigationTitle de qualquer jeito.
    @available(macOS 14.0, *)
    public var sceneBridgingOptions: NSHostingSceneBridgingOptions = .all
}

/// O que um NSHostingView/NSHostingController leva da cena do SwiftUI para a janela.
@available(macOS 14.0, *)
public struct NSHostingSceneBridgingOptions: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static let title = NSHostingSceneBridgingOptions(rawValue: 1 << 0)
    public static let toolbars = NSHostingSceneBridgingOptions(rawValue: 1 << 1)
    public static let all: NSHostingSceneBridgingOptions = [.title, .toolbars]
}

/// Opções de como um NSHostingView/NSHostingController reflete o tamanho do conteúdo SwiftUI.
@available(macOS 13.0, *)
public struct NSHostingSizingOptions: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static let minSize = NSHostingSizingOptions(rawValue: 1 << 0)
    public static let intrinsicContentSize = NSHostingSizingOptions(rawValue: 1 << 1)
    public static let maxSize = NSHostingSizingOptions(rawValue: 1 << 2)
    public static let preferredContentSize = NSHostingSizingOptions(rawValue: 1 << 3)
    public static let standardBounds: NSHostingSizingOptions = [.minSize, .intrinsicContentSize, .maxSize]
}

/// Um view controller do AppKit que gerencia uma hierarquia de views do SwiftUI.
@available(macOS 10.15, *)
open class NSHostingController<Content>: NSViewController where Content: View {
    private let _mosHostingView: NSHostingView<Content>

    public init(rootView: Content) {
        _mosHostingView = NSHostingView(rootView: rootView)
        super.init(nibName: nil, bundle: nil)
        view = _mosHostingView
    }

    public init?(coder: NSCoder, rootView: Content) {
        _mosHostingView = NSHostingView(rootView: rootView)
        super.init(nibName: nil, bundle: nil)
        view = _mosHostingView
    }

    public required override init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    public var rootView: Content {
        get { _mosHostingView.rootView }
        set { _mosHostingView.rootView = newValue }
    }

    open override func loadView() { view = _mosHostingView }

    // MARK: membros públicos do NSHostingController do SDK

    /// Desenha o conteúdo agora, como se `seconds` tivessem passado (o mOS desenha o estado atual).
    public func _render(seconds: Double) { _mosHostingView._renderForTest(interval: seconds) }
    /// Visita as views identificadas da hierarquia. O mOS não publica proxies de views identificadas: não visita nenhuma.
    public func _forEachIdentifiedView(body: (_IdentifiedViewProxy) -> Void) {}
    /// A configuração do renderizador, a mesma do NSHostingView.
    @available(macOS 11.0, *)
    public final var _rendererConfiguration: _RendererConfiguration {
        get { _mosHostingView._rendererConfiguration }
        set { _mosHostingView._rendererConfiguration = newValue }
    }
    /// O objeto do renderizador da Apple; o mOS não tem um.
    @available(macOS 11.0, *)
    public final var _rendererObject: AnyObject? { _mosHostingView._rendererObject }

    public func sizeThatFits(in size: CGSize) -> CGSize { _mosHostingView.mosSizeThatFits(size) }

    @available(macOS 13.0, *)
    public var sizingOptions: NSHostingSizingOptions {
        get { _mosHostingView.sizingOptions }
        set { _mosHostingView.sizingOptions = newValue }
    }

    @available(macOS 13.3, *)
    public var safeAreaRegions: SafeAreaRegions {
        get { _mosHostingView.safeAreaRegions }
        set { _mosHostingView.safeAreaRegions = newValue }
    }

    @available(macOS 14.0, *)
    public var sceneBridgingOptions: NSHostingSceneBridgingOptions {
        get { _mosHostingView.sceneBridgingOptions }
        set { _mosHostingView.sceneBridgingOptions = newValue }
    }
}

#endif
