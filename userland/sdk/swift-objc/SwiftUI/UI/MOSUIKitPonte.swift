// mOS — UIViewRepresentable do SwiftUI de iOSSupport (Mac Catalyst), que o mOS serve com o mesmo SwiftUI.framework.
// Protocolo, contexto e implementações padrão com as assinaturas do x86_64-apple-ios-macabi.swiftinterface do SDK.
// A ponte é a mesma do NSViewRepresentable (MOSRepresentable.swift): o SwiftUI do mOS hospeda NSViews, e a UIView
// entra pela NSView que o UIKit do mOS dá para ela (mos_uikit_vista_hospedeira, UIKitCore.m: uma UIWindow sem
// NSWindow desenhada por uma _UIHostingView, com os toques do UIKit). O SwiftUI acha a função por dlsym e não liga
// com o UIKit; um app que não carrega o UIKit ganha uma NSView vazia.
public import AppKit
public import Foundation
public import OpenSwiftUICore

// MARK: - UIViewRepresentable

@available(macOS 10.15, *)
@preconcurrency
@MainActor
public protocol UIViewRepresentable: View where Body == Never {
    associatedtype UIViewType: UIView
    func makeUIView(context: Context) -> UIViewType
    func updateUIView(_ uiView: UIViewType, context: Context)
    static func dismantleUIView(_ uiView: UIViewType, coordinator: Coordinator)
    associatedtype Coordinator = Void
    func makeCoordinator() -> Coordinator
    func _identifiedViewTree(in uiView: UIViewType) -> _IdentifiedViewTree
    @available(macOS 13.0, *)
    func sizeThatFits(_ proposal: ProposedViewSize, uiView: UIViewType, context: Context) -> CGSize?
    func _overrideSizeThatFits(_ size: inout CGSize, in proposedSize: _ProposedSize, uiView: UIViewType)
    func _overrideLayoutTraits(_ layoutTraits: inout _LayoutTraits, for uiView: UIViewType)
    @available(macOS 11.3, *)
    static func _modifyBridgedViewInputs(_ inputs: inout _ViewInputs)
    @available(macOS 14.0, *)
    static func _layoutOptions(_ provider: UIViewType) -> LayoutOptions
    typealias Context = UIViewRepresentableContext<Self>
    @available(macOS 14.0, *)
    typealias LayoutOptions = _PlatformViewRepresentableLayoutOptions
}

@available(macOS 10.15, *)
extension UIViewRepresentable where Coordinator == () {
    public func makeCoordinator() -> Coordinator { () }
}

@available(macOS 10.15, *)
extension UIViewRepresentable {
    @available(macOS 12.0, *)
    public func _resetUIView(_ uiView: UIViewType, coordinator: Coordinator, destroy: () -> Void) { destroy() }
    public static func dismantleUIView(_ uiView: UIViewType, coordinator: Coordinator) {}

    nonisolated public static func _makeView(view: _GraphValue<Self>, inputs: _ViewInputs) -> _ViewOutputs {
        _MOSRepresentableView<_MOSUIViewBridge<Self>>._makeView(view: view[\._mosBridged], inputs: inputs)
    }
    nonisolated public static func _makeViewList(view: _GraphValue<Self>, inputs: _ViewListInputs) -> _ViewListOutputs {
        _MOSRepresentableView<_MOSUIViewBridge<Self>>._makeViewList(view: view[\._mosBridged], inputs: inputs)
    }
    public func _identifiedViewTree(in uiView: UIViewType) -> _IdentifiedViewTree { .empty }
    @available(macOS 13.0, *)
    public func sizeThatFits(_ proposal: ProposedViewSize, uiView: UIViewType, context: Context) -> CGSize? { nil }
    public func _overrideSizeThatFits(_ size: inout CGSize, in proposedSize: _ProposedSize, uiView: UIViewType) {}
    public func _overrideLayoutTraits(_ layoutTraits: inout _LayoutTraits, for uiView: UIViewType) {}
    @available(macOS 11.3, *)
    public static func _modifyBridgedViewInputs(_ inputs: inout _ViewInputs) {}
    @available(macOS 14.0, *)
    public static func _layoutOptions(_ provider: UIViewType) -> LayoutOptions { .init(rawValue: 1) }
    public var body: Never { fatalError("body de uma UIViewRepresentable não existe: \(Self.self)") }

    nonisolated var _mosBridged: _MOSRepresentableView<_MOSUIViewBridge<Self>> { .init(bridge: _MOSUIViewBridge(base: self)) }
}

@available(macOS 10.15, *)
@preconcurrency
@MainActor
public struct UIViewRepresentableContext<Representable> where Representable: UIViewRepresentable {
    var values: RepresentableContextValues
    public let coordinator: Representable.Coordinator
    public var transaction: Transaction { values.transaction }
    public var environment: EnvironmentValues { values.environment }

    init(coordinator: Representable.Coordinator, transaction: Transaction, environment: EnvironmentValues) {
        values = RepresentableContextValues(preferenceBridge: nil, transaction: transaction, environmentStorage: .eager(environment))
        self.coordinator = coordinator
    }
}

@available(macOS 15.0, *)
extension UIViewRepresentableContext {
    /// Sem animação na transação: aplica e completa na hora, como no NSViewRepresentableContext do mOS.
    public func animate(changes: () -> Void, completion: (() -> Void)? = nil) {
        changes()
        completion?()
    }
}

// MARK: - ponte

/// A NSView que desenha uma UIView, pedida ao UIKit do mOS (cada UIView ganha uma, guardada pelo UIKit).
private func _mosHospedeira(_ vista: UIView) -> NSView {
    typealias Funcao = @convention(c) (UnsafeMutableRawPointer) -> UnsafeMutableRawPointer?
    struct Cache { nonisolated(unsafe) static var funcao: Funcao? = {
        guard let p = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "mos_uikit_vista_hospedeira") else { return nil }
        return unsafeBitCast(p, to: Funcao.self)
    }() }
    if let f = Cache.funcao, let p = f(Unmanaged.passUnretained(vista as AnyObject).toOpaque()) {
        return Unmanaged<NSView>.fromOpaque(p).takeUnretainedValue()
    }
    return NSView(frame: .zero)
}

struct _MOSUIViewBridge<R: UIViewRepresentable>: _MOSBridge {
    let base: R
    func makeCoordinator() -> R.Coordinator { base.makeCoordinator() }
    func make(_ c: R.Coordinator, _ t: Transaction, _ e: EnvironmentValues) -> R.UIViewType {
        base.makeUIView(context: .init(coordinator: c, transaction: t, environment: e))
    }
    func update(_ p: R.UIViewType, _ c: R.Coordinator, _ t: Transaction, _ e: EnvironmentValues) {
        base.updateUIView(p, context: .init(coordinator: c, transaction: t, environment: e))
        _mosHospedeira(p).needsDisplay = true
    }
    static func dismantle(_ p: R.UIViewType, _ c: R.Coordinator) { R.dismantleUIView(p, coordinator: c) }
    func view(of p: R.UIViewType) -> NSView { _mosHospedeira(p) }
    func sizeThatFits(_ proposal: ProposedViewSize, _ p: R.UIViewType, _ c: R.Coordinator, _ e: EnvironmentValues) -> CGSize? {
        base.sizeThatFits(proposal, uiView: p, context: .init(coordinator: c, transaction: Transaction.current, environment: e))
    }
    func overrideSize(_ size: inout CGSize, _ proposal: _ProposedSize, _ p: R.UIViewType) {
        base._overrideSizeThatFits(&size, in: proposal, uiView: p)
    }
}

// MARK: - UIHostingController

/// A UIView do UIKit do mOS que leva uma NSView (mos_uikit_vista_com_nsview, UIKitCore.m), achada por dlsym.
private func _mosVistaComNSView(_ ns: NSView) -> UIView? {
    typealias Funcao = @convention(c) (UnsafeMutableRawPointer) -> UnsafeMutableRawPointer?
    struct Cache { nonisolated(unsafe) static var funcao: Funcao? = {
        guard let p = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "mos_uikit_vista_com_nsview") else { return nil }
        return unsafeBitCast(p, to: Funcao.self)
    }() }
    guard let f = Cache.funcao, let p = f(Unmanaged.passUnretained(ns).toOpaque()) else { return nil }
    return Unmanaged<UIView>.fromOpaque(p).takeUnretainedValue()
}

/// Um UIViewController cuja view é uma hierarquia SwiftUI, com as assinaturas do SwiftUI de iOSSupport. A view é a
/// NSHostingView do mOS dentro de uma UIView que o UIKit do mOS põe na janela (mos_uikit_vista_com_nsview).
@available(macOS 10.15, *)
@preconcurrency
@MainActor
open class UIHostingController<Content>: UIViewController where Content: View {
    private var _raiz: Content
    private var _hospedeira: NSHostingView<Content>?

    public var rootView: Content {
        get { _raiz }
        set { _raiz = newValue; _hospedeira?.rootView = newValue }
    }

    public init(rootView: Content) {
        _raiz = rootView
        super.init(nibName: nil, bundle: nil)
    }

    public init?(coder aDecoder: NSCoder, rootView: Content) {
        _raiz = rootView
        super.init(coder: aDecoder)
    }

    /// Sem a raiz não há o que mostrar, como no SwiftUI da Apple fora de um storyboard com o init(coder:rootView:).
    public required override init?(coder aDecoder: NSCoder) {
        return nil
    }

    open override func loadView() {
        let h = NSHostingView(rootView: _raiz)
        _hospedeira = h
        if let v = _mosVistaComNSView(h) { view = v } else { super.loadView() }
    }

    /// O tamanho que a hierarquia SwiftUI pede para a proposta dada.
    open func sizeThatFits(in size: CGSize) -> CGSize {
        if _hospedeira == nil { loadView() }
        return _hospedeira?.fittingSize ?? .zero
    }
}
