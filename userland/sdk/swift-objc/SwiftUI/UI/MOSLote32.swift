// mOS: lote 32 do SwiftUI. O Picker de várias fontes (um controle para a seleção de vários valores ao mesmo tempo, como
// o da Apple: mostra o valor da primeira fonte e grava a escolha em todas) e os inits com rótulo do valor atual.
public import Foundation
public import OpenSwiftUICore
public import DeveloperToolsSupport

@available(macOS 14.0, *)
extension Binding {
    /// Uma seleção sobre várias fontes: lê a primeira e grava em todas.
    fileprivate static func _mosDeFontes<C>(_ fontes: C, _ caminho: KeyPath<C.Element, Binding<Value>>) -> Binding<Value>?
    where C: RandomAccessCollection {
        guard let primeira = fontes.first else { return nil }
        return Binding(get: { primeira[keyPath: caminho].wrappedValue },
                       set: { novo in for f in fontes { f[keyPath: caminho].wrappedValue = novo } })
    }
}

@available(macOS 14.0, *)
extension Picker {
    public init<C>(sources: C, selection: KeyPath<C.Element, Binding<SelectionValue>>, @ViewBuilder content: () -> Content,
                   @ViewBuilder label: () -> Label) where C: RandomAccessCollection {
        if let b = Binding._mosDeFontes(sources, selection) {
            self.init(selection: b, content: content, label: label)
        } else {
            let l = label()
            self.init(selection: Binding(get: { fatalError("mOS: Picker sem fontes") }, set: { _ in }), content: content) { l }
            semFontes = true
        }
    }

    public init<C, V>(sources: C, selection: KeyPath<C.Element, Binding<SelectionValue>>, @ViewBuilder content: () -> Content,
                      @ViewBuilder label: () -> Label, @ViewBuilder currentValueLabel: () -> V)
    where C: RandomAccessCollection, V: View {
        self.init(sources: sources, selection: selection, content: content, label: label)
    }
}

@available(macOS 14.0, *)
extension Picker where Label == Text {
    public init<C>(_ titleKey: LocalizedStringKey, sources: C, selection: KeyPath<C.Element, Binding<SelectionValue>>,
                   @ViewBuilder content: () -> Content) where C: RandomAccessCollection {
        self.init(sources: sources, selection: selection, content: content) { Text(titleKey) }
    }
    @_disfavoredOverload
    public init<C, S>(_ title: S, sources: C, selection: KeyPath<C.Element, Binding<SelectionValue>>,
                      @ViewBuilder content: () -> Content) where C: RandomAccessCollection, S: StringProtocol {
        self.init(sources: sources, selection: selection, content: content) { Text(title) }
    }
    public init<V>(_ titleKey: LocalizedStringKey, selection: Binding<SelectionValue>, @ViewBuilder content: () -> Content,
                   @ViewBuilder currentValueLabel: () -> V) where V: View {
        self.init(selection: selection, content: content) { Text(titleKey) }
    }
    @_disfavoredOverload
    public init<S, V>(_ title: S, selection: Binding<SelectionValue>, @ViewBuilder content: () -> Content,
                      @ViewBuilder currentValueLabel: () -> V) where S: StringProtocol, V: View {
        self.init(selection: selection, content: content) { Text(title) }
    }
    public init<C, V>(_ titleKey: LocalizedStringKey, sources: C, selection: KeyPath<C.Element, Binding<SelectionValue>>,
                      @ViewBuilder content: () -> Content, @ViewBuilder currentValueLabel: () -> V)
    where C: RandomAccessCollection, V: View {
        self.init(sources: sources, selection: selection, content: content) { Text(titleKey) }
    }
    @_disfavoredOverload
    public init<C, S, V>(_ title: S, sources: C, selection: KeyPath<C.Element, Binding<SelectionValue>>,
                         @ViewBuilder content: () -> Content, @ViewBuilder currentValueLabel: () -> V)
    where C: RandomAccessCollection, S: StringProtocol, V: View {
        self.init(sources: sources, selection: selection, content: content) { Text(title) }
    }
}

@available(macOS 14.0, *)
extension Picker where Label == _MOSRotuloComImagem {
    public init<C>(_ titleKey: LocalizedStringKey, image: ImageResource, sources: C,
                   selection: KeyPath<C.Element, Binding<SelectionValue>>, @ViewBuilder content: () -> Content)
    where C: RandomAccessCollection, C.Element == Binding<SelectionValue> {
        self.init(sources: sources, selection: selection, content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<C, S>(_ title: S, image: ImageResource, sources: C,
                      selection: KeyPath<C.Element, Binding<SelectionValue>>, @ViewBuilder content: () -> Content)
    where C: RandomAccessCollection, S: StringProtocol, C.Element == Binding<SelectionValue> {
        self.init(sources: sources, selection: selection, content: content) { _MOSRotuloComImagem(title, image: image) }
    }
    public init<V>(_ titleKey: LocalizedStringKey, image: ImageResource, selection: Binding<SelectionValue>,
                   @ViewBuilder content: () -> Content, @ViewBuilder currentValueLabel: () -> V) where V: View {
        self.init(selection: selection, content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S, V>(_ title: S, image: ImageResource, selection: Binding<SelectionValue>,
                      @ViewBuilder content: () -> Content, @ViewBuilder currentValueLabel: () -> V) where S: StringProtocol, V: View {
        self.init(selection: selection, content: content) { _MOSRotuloComImagem(title, image: image) }
    }
    public init<C, V>(_ titleKey: LocalizedStringKey, image: ImageResource, sources: C,
                      selection: KeyPath<C.Element, Binding<SelectionValue>>, @ViewBuilder content: () -> Content,
                      @ViewBuilder currentValueLabel: () -> V)
    where C: RandomAccessCollection, V: View, C.Element == Binding<SelectionValue> {
        self.init(sources: sources, selection: selection, content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<C, S, V>(_ title: S, image: ImageResource, sources: C,
                         selection: KeyPath<C.Element, Binding<SelectionValue>>, @ViewBuilder content: () -> Content,
                         @ViewBuilder currentValueLabel: () -> V)
    where C: RandomAccessCollection, S: StringProtocol, V: View, C.Element == Binding<SelectionValue> {
        self.init(sources: sources, selection: selection, content: content) { _MOSRotuloComImagem(title, image: image) }
    }
}
