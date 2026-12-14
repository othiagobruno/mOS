// mOS — ciclo de vida do app SwiftUI na variante com interop ObjC (substitui, nesta variante, o
// OpenSwiftUIMOS/App/MOSApp.swift da variante nativa). Abre a janela do AppKit do mOS (mos_run_app) e põe nela um
// NSHostingView com a primeira cena: assim um app com @main App tem o mesmo hosting de um app AppKit com
// NSHostingView — redimensionar refaz o layout sem perder estado, NSViewRepresentable vira subview e os eventos e o
// foco vêm do próprio NSHostingView. O @NSApplicationDelegateAdaptor recebe o que o delegate interno não trata.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import Combine
import Foundation
@_spi(ForOpenSwiftUIOnly)
@_spi(StdoutRenderer)
import OpenSwiftUICore
import MOSBridge

final class _MOSAppState {
    var hosting: NSView?
    var start: ((UnsafeMutableRawPointer, CGSize) -> Void)?
}

nonisolated(unsafe) let _mosApp = _MOSAppState()

func runMOSApp<Application>(_ app: Application) -> Never where Application: App {
    _mosApp.start = { content, size in
        var root: AnyView?
        var sceneTitle: String?
        Update.dispatchImmediately(reason: nil) {
            let graph = AppGraph(app: app)
            graph.instantiate()
            AppGraph.shared = graph
            if let item = graph.rootSceneList?.items.first {
                root = AnyView(item.value.view.environment(\.self, item.environment))
                sceneTitle = item.title?._resolveText(in: item.environment)
            }
        }
        guard var root else { return }
        // como no macOS: a janela da WindowGroup abre com pelo menos o tamanho mínimo do conteúdo (o
        // .frame(minWidth:minHeight:) da raiz) e não encolhe abaixo dele
        root = AnyView(_MOSJanelaMinima { root })
        // WindowGroup(title:) dá o título da janela; sem ele fica o nome do app (o do macOS)
        if let sceneTitle, !sceneTitle.isEmpty { sceneTitle.withCString { mos_set_window_title($0) } }
        let hosting = NSHostingView(rootView: root)
        _mosApp.hosting = hosting
        mos_add_subview(content, Unmanaged.passUnretained(hosting).toOpaque())
        MOSFocusManager.shared.onChange = { _MOSHostingState.renderAll() }
    }
    _mosAppName().withCString { title in
        mos_run_app(title, 640, 480, { _, content, w, h in
            if _mosApp.hosting == nil, let content { _mosApp.start?(content, CGSize(width: w, height: h)) }
            _mosApp.hosting?.frame = CGRect(x: 0, y: 0, width: w, height: h)
        }, nil)
    }
    exit(0)
}

/// Mede o mínimo do conteúdo (proposta zero, como o NSHostingView da Apple faz para o contentMinSize) e, se a janela
/// for menor, aumenta a janela uma vez para esse mínimo e guarda o mínimo nela.
struct _MOSJanelaMinima: Layout {
    nonisolated(unsafe) static var aplicado = CGSize.zero
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        guard let s = subviews.first else { return .zero }
        let p = proposal.replacingUnspecifiedDimensions()
        let m = s.sizeThatFits(.zero)
        Self.ajustar(minimo: m, atual: p)
        return s.sizeThatFits(proposal)
    }
    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        subviews.first?.place(at: bounds.origin, anchor: .topLeading, proposal: ProposedViewSize(bounds.size))
    }
    static func ajustar(minimo m: CGSize, atual p: CGSize) {
        let w = min(max(m.width.isFinite ? m.width : 0, 0), 4000), h = min(max(m.height.isFinite ? m.height : 0, 0), 3000)
        guard w > p.width + 0.5 || h > p.height + 0.5 else { return }
        let alvo = CGSize(width: max(w, p.width), height: max(h, p.height))
        guard alvo != aplicado, let jp = mos_main_window() else { return }
        aplicado = alvo
        DispatchQueue.main.async {
            // o NSWindow do header do mOS não declara esses métodos: chama pelo objc_msgSend com a assinatura certa
            guard let f = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "objc_msgSend") else { return }
            typealias Tam = @convention(c) (UnsafeMutableRawPointer, Selector, CGSize) -> Void
            typealias Nada = @convention(c) (UnsafeMutableRawPointer, Selector) -> Void
            let tam = unsafeBitCast(f, to: Tam.self), nada = unsafeBitCast(f, to: Nada.self)
            tam(jp, Selector(("setContentMinSize:")), CGSize(width: w, height: h))
            tam(jp, Selector(("setContentSize:")), alvo)
            nada(jp, Selector(("center")))
        }
    }
}

/// Nome do app como o macOS o mostra no título de uma janela sem título próprio: CFBundleDisplayName,
/// CFBundleName ou, fora de um bundle, o nome do processo.
func _mosAppName() -> String {
    for key in ["CFBundleDisplayName", "CFBundleName"] {
        if let s = Bundle.main.object(forInfoDictionaryKey: key) as? String, !s.isEmpty { return s }
    }
    return ProcessInfo.processInfo.processName
}

// MARK: - NSApplicationDelegateAdaptor

/// Cria o delegate do app (uma vez) e o liga ao NSApplication do mOS.
@available(macOS 11.0, *)
@MainActor
@propertyWrapper
public struct NSApplicationDelegateAdaptor<DelegateType>: DynamicProperty where DelegateType: NSObject, DelegateType: NSApplicationDelegate {
    let delegate: DelegateType

    public init(_ delegateType: DelegateType.Type = DelegateType.self) {
        let d = _MOSAppDelegateStore.shared(delegateType)
        delegate = d
    }

    public var wrappedValue: DelegateType { delegate }
}

@available(macOS 11.0, *)
extension NSApplicationDelegateAdaptor where DelegateType: ObservableObject {
    public init(_ delegateType: DelegateType.Type = DelegateType.self) {
        delegate = _MOSAppDelegateStore.shared(delegateType)
    }

    public var projectedValue: ObservedObject<DelegateType>.Wrapper { ObservedObject(wrappedValue: delegate).projectedValue }
}

/// O delegate é um só por processo (o App é recriado pelo grafo, o delegate não).
enum _MOSAppDelegateStore {
    nonisolated(unsafe) static var instance: AnyObject?

    static func shared<D: NSObject & NSApplicationDelegate>(_ type: D.Type) -> D {
        if let d = instance as? D { return d }
        let d = type.init()
        instance = d
        mos_set_app_delegate(Unmanaged.passUnretained(d).toOpaque())
        return d
    }
}
#endif
