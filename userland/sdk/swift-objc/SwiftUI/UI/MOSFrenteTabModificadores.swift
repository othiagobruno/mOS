// mOS — os modificadores de TabContent do SwiftUI (macOS 15). Os que têm par em View (disabled, hidden, help,
// acessibilidade, contextMenu, popover, arrastar e soltar, swipeActions) valem para a página da aba. Os de posição e
// personalização da barra lateral (tabPlacement, pinned, sidebarOnly, visibility, defaultVisibility, customizationID,
// customizationBehavior, defaultSectionExpansion, sectionActions, springLoadingBehavior) e o badge da aba ficam
// guardados sem efeito: a barra de abas do mOS é uma fila simples de rótulos.
public import Foundation
public import OpenSwiftUICore
public import CoreTransferable

/// Uma aba com um modificador: a view da aba passa pela transformação quando o construtor a pede.
@available(macOS 15.0, *)
public struct _MOSTabModificada<Base: TabContent, V: View>: TabContent {
    public typealias TabValue = Base.TabValue
    let base: Base
    let transformar: (Base._IdentifiedView) -> V
    @MainActor @preconcurrency public var _identifiedView: V { transformar(base._identifiedView) }
    @MainActor @preconcurrency public var body: _MOSTabModificada<Base, V> { return self }
}

@available(macOS 15.0, *)
extension TabContent {
    func _mos<V: View>(_ f: @escaping (Self._IdentifiedView) -> V) -> _MOSTabModificada<Self, V> {
        _MOSTabModificada(base: self, transformar: f)
    }
    func _mosGuardado() -> _MOSTabModificada<Self, Self._IdentifiedView> { _mos { $0 } }

    // MARK: badge (guardado: o rótulo já está na barra quando o modificador chega)
    public func badge(_ count: Int) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func badge(_ label: Text?) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func badge(_ key: LocalizedStringKey) -> some TabContent<Self.TabValue> { _mosGuardado() }
    @_disfavoredOverload
    public func badge<S>(_ label: S) -> some TabContent<Self.TabValue> where S: StringProtocol { _mosGuardado() }
    @_disfavoredOverload @_alwaysEmitIntoClient
    public func badge(_ resource: LocalizedStringResource) -> some TabContent<Self.TabValue> { badge(String(localized: resource)) }

    // MARK: estado
    public func disabled(_ disabled: Bool) -> some TabContent<Self.TabValue> { _mos { $0.disabled(disabled) } }
    public func hidden(_ hidden: Bool = true) -> some TabContent<Self.TabValue> { _mos { $0.opacity(hidden ? 0 : 1) } }

    // MARK: ajuda
    public func help(_ text: Text) -> some TabContent<Self.TabValue> { _mos { $0.help(text) } }
    public func help(_ textKey: LocalizedStringKey) -> some TabContent<Self.TabValue> { _mos { $0.help(textKey) } }
    @_disfavoredOverload
    public func help(_ textResource: LocalizedStringResource) -> some TabContent<Self.TabValue> {
        let t = Text(verbatim: String(localized: textResource))
        return _mos { $0.help(t) }
    }
    @_disfavoredOverload
    public func help<S>(_ text: S) -> some TabContent<Self.TabValue> where S: StringProtocol {
        let t = Text(text)
        return _mos { $0.help(t) }
    }

    // MARK: acessibilidade
    public func accessibilityLabel(_ label: Text, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityLabel(label) }
    }
    public func accessibilityLabel(_ labelKey: LocalizedStringKey, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityLabel(Text(labelKey)) }
    }
    @_disfavoredOverload
    public func accessibilityLabel<S>(_ label: S, isEnabled: Bool = true) -> some TabContent<Self.TabValue> where S: StringProtocol {
        let t = Text(label)
        return _mos { $0.accessibilityLabel(t) }
    }
    @_disfavoredOverload @_alwaysEmitIntoClient
    public func accessibilityLabel(_ label: LocalizedStringResource, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        accessibilityLabel(String(localized: label), isEnabled: isEnabled)
    }
    public func accessibilityHint(_ hint: Text, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityHint(hint) }
    }
    public func accessibilityHint(_ hintKey: LocalizedStringKey, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityHint(Text(hintKey)) }
    }
    @_disfavoredOverload
    public func accessibilityHint<S>(_ hint: S, isEnabled: Bool = true) -> some TabContent<Self.TabValue> where S: StringProtocol {
        let t = Text(hint)
        return _mos { $0.accessibilityHint(t) }
    }
    @_disfavoredOverload @_alwaysEmitIntoClient
    public func accessibilityHint(_ hint: LocalizedStringResource, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        accessibilityHint(String(localized: hint), isEnabled: isEnabled)
    }
    public func accessibilityValue(_ valueDescription: Text, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityValue(valueDescription) }
    }
    public func accessibilityValue(_ valueKey: LocalizedStringKey, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityValue(Text(valueKey)) }
    }
    @_disfavoredOverload
    public func accessibilityValue<S>(_ value: S, isEnabled: Bool = true) -> some TabContent<Self.TabValue> where S: StringProtocol {
        let t = Text(value)
        return _mos { $0.accessibilityValue(t) }
    }
    @_disfavoredOverload @_alwaysEmitIntoClient
    public func accessibilityValue(_ valueResource: LocalizedStringResource, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        accessibilityValue(String(localized: valueResource), isEnabled: isEnabled)
    }
    public func accessibilityIdentifier(_ identifier: String, isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mos { $0.accessibilityIdentifier(identifier) }
    }
    public func accessibilityInputLabels(_ inputLabelKeys: [LocalizedStringKey], isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mosGuardado()
    }
    public func accessibilityInputLabels(_ inputLabels: [Text], isEnabled: Bool = true) -> some TabContent<Self.TabValue> {
        _mosGuardado()
    }
    @_disfavoredOverload
    public func accessibilityInputLabels<S>(_ inputLabels: [S], isEnabled: Bool = true) -> some TabContent<Self.TabValue>
        where S: StringProtocol {
        let l = inputLabels.map { String($0) }
        return _mos { $0.accessibilityInputLabels(l) }
    }

    // MARK: menus e popovers
    public func contextMenu<M>(@ViewBuilder menuItems: () -> M) -> some TabContent<Self.TabValue> where M: View {
        let m = menuItems()
        return _mos { $0.contextMenu { m } }
    }
    public func popover<Content>(isPresented: Binding<Bool>, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds),
                                 arrowEdge: Edge? = nil, @ViewBuilder content: @escaping () -> Content) -> some TabContent<Self.TabValue>
        where Content: View {
        _mos { $0.popover(isPresented: isPresented, attachmentAnchor: attachmentAnchor, arrowEdge: arrowEdge ?? .top, content: content) }
    }
    public func popover<Item, Content>(item: Binding<Item?>, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds),
                                       arrowEdge: Edge? = nil, @ViewBuilder content: @escaping (Item) -> Content)
        -> some TabContent<Self.TabValue> where Item: Identifiable, Content: View {
        _mos { $0.popover(item: item, attachmentAnchor: attachmentAnchor, arrowEdge: arrowEdge ?? .top, content: content) }
    }
    public func swipeActions<T>(edge: HorizontalEdge = .trailing, allowsFullSwipe: Bool = true,
                                @ViewBuilder content: () -> T) -> some TabContent<Self.TabValue> where T: View {
        let c = content()
        return _mos { $0.swipeActions(edge: edge, allowsFullSwipe: allowsFullSwipe) { c } }
    }

    // MARK: arrastar e soltar
    public func draggable<T>(_ payload: @autoclosure @escaping () -> T) -> some TabContent<Self.TabValue> where T: Transferable {
        _mos { $0.draggable(payload()) }
    }
    public func dropDestination<T>(for payloadType: T.Type = T.self, action: @escaping ([T]) -> Void) -> some TabContent<Self.TabValue>
        where T: Transferable {
        _mos { $0.dropDestination(for: payloadType, action: { itens, _ in action(itens); return true }) }
    }
    public func dropDestination<T>(for payloadType: T.Type = T.self, isTargeted: Binding<Bool>,
                                   action: @escaping ([T]) -> Void) -> some TabContent<Self.TabValue> where T: Transferable {
        _mos { $0.dropDestination(for: payloadType, action: { itens, _ in action(itens); return true },
                                  isTargeted: { isTargeted.wrappedValue = $0 }) }
    }
    public func dropDestination<T>(for payloadType: T.Type = T.self, action: @escaping (String?, [T]) -> Void)
        -> some TabContent<Self.TabValue> where T: Transferable {
        _mos { $0.dropDestination(for: payloadType, action: { itens, _ in action(nil, itens); return true }) }
    }

    // MARK: posição e personalização (guardados)
    public func tabPlacement(_ placement: TabPlacement) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func pinned(_ isPinned: Bool) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func sidebarOnly(_ isSidebarOnly: Bool) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func visibility(_ visibility: Visibility, for placements: TabPlacement...) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func defaultVisibility(_ visibility: Visibility, for placements: AdaptableTabBarPlacement...) -> some TabContent<Self.TabValue> {
        _mosGuardado()
    }
    public func defaultVisibility(_ visibility: Visibility, for placements: TabPlacement...) -> some TabContent<Self.TabValue> {
        _mosGuardado()
    }
    public func customizationBehavior(_ behavior: TabCustomizationBehavior, for placements: TabPlacement...)
        -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func customizationID(_ id: String) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func customizationBehavior(_ behavior: TabCustomizationBehavior, for placements: AdaptableTabBarPlacement...)
        -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func defaultSectionExpansion(_ expansion: TabSectionExpansion) -> some TabContent<Self.TabValue> { _mosGuardado() }
    public func sectionActions<Content>(@ViewBuilder content: () -> Content) -> some TabContent<Self.TabValue> where Content: View {
        _mosGuardado()
    }
    public func springLoadingBehavior(_ behavior: SpringLoadingBehavior) -> some TabContent<Self.TabValue> { _mosGuardado() }
}
