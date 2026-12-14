// mOS — lote 14 do SwiftUI: modificadores públicos de View que o SwiftUICore do SDK exporta e o Core do mOS ainda
// não tinha, com as assinaturas do x86_64-apple-macos.swiftinterface do SwiftUICore.
//  - ignoresSafeArea(_:edges:alignment:): a mesma expansão da área segura do ignoresSafeArea(_:edges:); o
//    alinhamento só decide onde fica o conteúdo quando a expansão não cabe, e o mOS mantém o do layout.
//  - controlSize(_:) com faixa: o tamanho do ambiente fica dentro da faixa (o mais próximo dos que ela contém).
//  - _onBindingChange: chama a ação quando o valor do Binding muda.
//  - Os de outras plataformas ou de recursos que o mOS não desenha devolvem a view: dobradiça, recentralização do
//    mundo (visionOS), grupos e efeitos de hover do iPad/visionOS, vidro (glassEffect*), arranjos de split e de
//    sobreposição, guia de margens de conteúdo, borda de campo de texto.
//  - O Core do mOS compila sem _Concurrency: as ações de onWorldRecenter e o _onBindingChange ficam sem @MainActor.
public import Foundation
public import CoreGraphics

@available(macOS 10.15, *)
extension View {
    // MARK: área segura e tamanho de controle

    @available(macOS 26.0, *)
    nonisolated public func ignoresSafeArea(_ regions: SafeAreaRegions = .all, edges: Edge.Set = .all,
                                            alignment: Alignment?) -> some View {
        ignoresSafeArea(regions, edges: edges)
    }

    @available(macOS 15.0, *)
    nonisolated public func controlSize<T>(_ range: T) -> some View where T: RangeExpression, T.Bound == ControlSize {
        transformEnvironment(\.controlSize) { tamanho in
            guard !range.contains(tamanho) else { return }
            let todos = ControlSize.allCases
            let atual = todos.firstIndex(of: tamanho) ?? 0
            let dentro = todos.indices.filter { range.contains(todos[$0]) }
            if let melhor = dentro.min(by: { abs($0 - atual) < abs($1 - atual) }) { tamanho = todos[melhor] }
        }
    }

    // MARK: mudança de Binding

    @available(macOS 14.0, *)
    public func _onBindingChange<Value>(_ binding: Binding<Value>, perform action: @escaping (Value) -> Void) -> some View
    where Value: Equatable {
        onChange(of: binding.wrappedValue) { _, novo in action(novo) }
    }

    // MARK: margens, arranjos e campos

    @available(macOS 26.0, *)
    nonisolated public func contentMargins(for guide: ContentMarginGuide, edges: Edge.Set = .all,
                                           alignment: Alignment? = nil) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func overlayArrangementEdge(_ edge: HorizontalEdge?) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func overlayArrangementEdge(_ edge: VerticalEdge?) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func splitArrangementFixedLayoutSize(horizontal: Bool = true, vertical: Bool = true) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func splitArrangementLayoutRatio(_ ratio: CGFloat?) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func splitArrangementLayoutRatio(minHorizontal: CGFloat? = nil, idealHorizontal: CGFloat? = nil,
                                                        maxHorizontal: CGFloat? = nil, minVertical: CGFloat? = nil,
                                                        idealVertical: CGFloat? = nil, maxVertical: CGFloat? = nil) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func splitArrangementLayoutSize(minWidth: CGFloat? = nil, idealWidth: CGFloat? = nil,
                                                       maxWidth: CGFloat? = nil, minHeight: CGFloat? = nil,
                                                       idealHeight: CGFloat? = nil, maxHeight: CGFloat? = nil) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func textInputBorderShape(_ shape: TextInputBorderShape) -> some View { self }

    // MARK: hover de outras plataformas (indisponíveis no macOS, como o CustomHoverEffect)

    @available(macOS, unavailable)
    nonisolated public func defaultHoverEffect(_ effect: some CustomHoverEffect) -> some View { self }
    @available(macOS, unavailable)
    nonisolated public func hoverEffect(_ effect: some CustomHoverEffect, in group: HoverEffectGroup?,
                                        isEnabled: Bool = true) -> some View { self }
    @available(macOS 15.0, *)
    nonisolated public func hoverEffectGroup() -> some View { self }
    @available(macOS 15.0, *)
    nonisolated public func hoverEffectGroup(_ group: HoverEffectGroup?) -> some View { self }
    @available(macOS 15.0, *)
    nonisolated public func hoverEffectGroup(id: String? = nil, in namespace: Namespace.ID,
                                             behavior: HoverEffectGroup.Behavior = .activatesGroup) -> some View { self }

    // MARK: vidro

    @available(macOS 26.0, *)
    nonisolated public func glassEffectID(_ id: (some (Hashable & Sendable))?, in namespace: Namespace.ID) -> some View { self }
    @available(macOS 26.0, *)
    public func glassEffectUnion(id: (some (Hashable & Sendable))?, namespace: Namespace.ID) -> some View { self }
    @available(macOS 26.0, *)
    public func glassEffectTransition(_ transition: GlassEffectTransition) -> some View { self }

    // MARK: outras plataformas

    @available(macOS 26.0, *)
    nonisolated public func onHingeChange(isEnabled: Bool = true,
                                          _ action: @escaping (_ oldContext: DeviceHingeContext, _ newContext: DeviceHingeContext) -> Void) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func onWorldRecenter(action: @escaping () -> Void) -> some View { self }
    @available(macOS 26.0, *)
    nonisolated public func onWorldRecenter(action: @escaping (_ event: WorldRecenterPhase) -> Void) -> some View { self }
}

@available(macOS 26.0, *)
extension ControlSize: Comparable {
    /// Na ordem dos casos: mini < small < regular < large < extraLarge.
    public static func < (lhs: ControlSize, rhs: ControlSize) -> Bool {
        let todos = ControlSize.allCases
        return (todos.firstIndex(of: lhs) ?? 0) < (todos.firstIndex(of: rhs) ?? 0)
    }
}
