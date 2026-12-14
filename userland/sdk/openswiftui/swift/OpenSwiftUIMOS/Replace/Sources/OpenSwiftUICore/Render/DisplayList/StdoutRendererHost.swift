//
//  StdoutRendererHost.swift
//  OpenSwiftUICore
//
//  mOS: cópia do upstream com respondedores de view ligados, `mosInterfaceProvider` (EventGraphHost/FocusHost
//  por `as(_:)`), `mosRequestUpdate` e `mosSetRootView`/`mosSetSurface` (raiz e tamanho novos sem recriar o
//  grafo). Só isso muda; o resto é o original.

#if !OPENSWIFTUI_SWIFTUI_RENDERER
package import Foundation   // CGSize em mosSetSurface

// MARK: - StdoutRendererHost

final package class StdoutRendererHost<Content>: ViewRendererHost, ViewGraphRenderDelegate where Content: View {
    typealias RootView = ModifiedContent<Content, HitTestBindingModifier>

    package let viewGraph: ViewGraph
    package let renderer: DisplayList.ViewRenderer
    package private(set) var rootView: Content
    package let environment: EnvironmentValues
    package private(set) var options: _RendererConfiguration.StdoutOptions

    package var currentTimestamp: Time = .zero
    package var propertiesNeedingUpdate: ViewRendererHostProperties = .all
    package var renderingPhase: ViewRenderingPhase = .none
    package var externalUpdateCount: Int = .zero

    /// mOS: interfaces extras que o host expõe por `as(_:)` (EventGraphHost para eventos, FocusHost para
    /// foco...). A camada do mOS (OpenSwiftUIMOS/App/MOSEvents.swift) registra aqui um adaptador; o valor
    /// devolvido precisa ser o existencial pedido (ex.: `adaptador as any EventGraphHost`).
    package var mosInterfaceProvider: ((Any.Type) -> Any?)?

    package init(
        rootView: Content,
        environment: EnvironmentValues,
        options: _RendererConfiguration.StdoutOptions
    ) {
        self.rootView = rootView
        self.environment = environment
        self.options = options
        Update.begin()
        // mOS: além de layout e DisplayList, pede os respondedores de view (hit testing e gestos).
        viewGraph = ViewGraph(rootViewType: RootView.self, requestedOutputs: [.displayList, .layout, .viewResponders])
        renderer = DisplayList.ViewRenderer(
            platform: .init(definition: StdoutPlatformViewDefinition.self)
        )
        renderer.configuration = .stdout(options)
        renderer.host = self
        initializeViewGraph()
        Update.end()
    }

    /// mOS: troca a raiz sem recriar o grafo (o @State das views que continuam na árvore fica)
    package func mosSetRootView(_ view: Content) {
        rootView = view
        invalidateProperties(.rootView, mayDeferUpdate: false)
    }

    /// mOS: novo tamanho da superfície (redimensionar a janela não recria o grafo)
    package func mosSetSurface(_ size: CGSize) {
        guard size != options.surface else { return }
        options.surface = size
        renderer.configuration = .stdout(options)
        invalidateProperties([.size, .containerSize], mayDeferUpdate: false)
    }

    /// mOS: instante (systemUptime) do último renderOnce. O render(interval:) avança o relógio do grafo
    /// (currentTimestamp) pelo intervalo dado; com intervalo zero o tempo ficava em 0 para sempre e nenhuma
    /// animação nem transição andava (a view removida ficava, a inserida não aparecia). O primeiro quadro vai
    /// com intervalo 0.
    package var mosLastRenderUptime: Time? = nil

    package func renderOnce() {
        let now = Time.systemUptime
        let interval = mosLastRenderUptime.map { max(now.seconds - $0.seconds, 0) } ?? 0
        mosLastRenderUptime = now
        render(interval: interval, targetTimestamp: nil)
    }

    package func updateRootView() {
        viewGraph.setRootView(Self.makeRootView(rootView))
    }

    package func updateEnvironment() {
        viewGraph.setEnvironment(environment)
    }

    package func updateTransform() {
        viewGraph.invalidateTransform()
    }

    package func updateSize() {
        viewGraph.setProposedSize(options.surface)
    }

    package func updateSafeArea() {
        viewGraph.setSafeAreaInsets(.zero)
    }

    package func updateContainerSize() {
        viewGraph.setContainerSize(.fixed(options.surface))
    }

    package func updateFocusStore() {}

    package func updateFocusedItem() {}

    package func updateFocusedValues() {}

    package func updateAccessibilityEnvironment() {}

    package func `as`<T>(_ type: T.Type) -> T? {
        if ViewGraphRenderDelegate.self == T.self {
            return unsafeBitCast(self as any ViewGraphRenderDelegate, to: T.self)
        } else if DisplayList.ViewRenderer.self == T.self {
            return unsafeBitCast(renderer, to: T.self)
        } else if let provided = mosInterfaceProvider?(T.self) {
            return provided as? T
        } else {
            return nil
        }
    }

    /// mOS: chamado quando o grafo pede outra atualização (animações, gestos com tempo); a camada do mOS
    /// liga isto ao canvas para redesenhar.
    package var mosRequestUpdate: ((Double) -> Void)?

    package func requestUpdate(after delay: Double) { mosRequestUpdate?(delay) }

    package var renderingRootView: AnyObject {
        self
    }

    package func updateRenderContext(_ context: inout ViewGraphRenderContext) {
        context.contentsScale = 1.0
        context.opaqueBackground = false
    }

    package func withMainThreadRender(wasAsync: Bool, _ body: () -> Time) -> Time {
        body()
    }
}

private final class StdoutPlatformViewDefinition: PlatformViewDefinition, @unchecked Sendable {}
#endif
