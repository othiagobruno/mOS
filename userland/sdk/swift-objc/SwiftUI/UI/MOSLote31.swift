// mOS: lote 31 do SwiftUI. Os inits com uma imagem do catálogo de recursos (ImageResource, do DeveloperToolsSupport):
// o rótulo vira Label(título, imagem) e o resto é o init com rótulo do mesmo controle.
public import Foundation
public import OpenSwiftUICore
public import DeveloperToolsSupport

/// O rótulo destes inits. Dentro das extensões, `Label` é o parâmetro genérico do controle, não o tipo.
public typealias _MOSRotuloComImagem = Label<Text, Image>

@available(macOS 14.0, *)
extension Label where Title == Text, Icon == Image {
    public init(_ titleKey: LocalizedStringKey, image resource: ImageResource) {
        self.init { Text(titleKey) } icon: { Image(resource) }
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image resource: ImageResource) where S: StringProtocol {
        self.init { Text(title) } icon: { Image(resource) }
    }
}

@available(macOS 14.0, *)
extension Button where Label == _MOSRotuloComImagem {
    @preconcurrency
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, action: @escaping @MainActor () -> Void) {
        self.init(action: action) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @preconcurrency @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, action: @escaping @MainActor () -> Void) where S: StringProtocol {
        self.init(action: action) { _MOSRotuloComImagem(title, image: image) }
    }
    @preconcurrency
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, role: ButtonRole?, action: @escaping @MainActor () -> Void) {
        self.init(role: role, action: action) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @preconcurrency @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, role: ButtonRole?, action: @escaping @MainActor () -> Void)
    where S: StringProtocol {
        self.init(role: role, action: action) { _MOSRotuloComImagem(title, image: image) }
    }
}

@available(macOS 14.0, *)
extension Toggle where Label == _MOSRotuloComImagem {
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, isOn: Binding<Bool>) {
        self.init(isOn: isOn) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, isOn: Binding<Bool>) where S: StringProtocol {
        self.init(isOn: isOn) { _MOSRotuloComImagem(title, image: image) }
    }
    public init<C>(_ titleKey: LocalizedStringKey, image: ImageResource, sources: C, isOn: KeyPath<C.Element, Binding<Bool>>)
    where C: RandomAccessCollection {
        self.init(sources: sources, isOn: isOn) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S, C>(_ title: S, image: ImageResource, sources: C, isOn: KeyPath<C.Element, Binding<Bool>>)
    where S: StringProtocol, C: RandomAccessCollection {
        self.init(sources: sources, isOn: isOn) { _MOSRotuloComImagem(title, image: image) }
    }
}

@available(macOS 14.0, *)
extension Menu where Label == _MOSRotuloComImagem {
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, @ViewBuilder content: () -> Content) {
        self.init(content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(content: content) { _MOSRotuloComImagem(title, image: image) }
    }
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, @ViewBuilder content: () -> Content,
                primaryAction: @escaping () -> Void) {
        self.init(content: content, label: { _MOSRotuloComImagem(titleKey, image: image) }, primaryAction: primaryAction)
    }
}

@available(macOS 14.0, *)
extension MenuBarExtra where Label == _MOSRotuloComImagem {
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content) {
        self.init(isInserted: isInserted, content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, isInserted: Binding<Bool>, @ViewBuilder content: () -> Content)
    where S: StringProtocol {
        self.init(isInserted: isInserted, content: content) { _MOSRotuloComImagem(title, image: image) }
    }
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, @ViewBuilder content: () -> Content) {
        self.init(content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(content: content) { _MOSRotuloComImagem(title, image: image) }
    }
}

@available(macOS 14.0, *)
extension Picker where Label == _MOSRotuloComImagem {
    public init(_ titleKey: LocalizedStringKey, image: ImageResource, selection: Binding<SelectionValue>,
                @ViewBuilder content: () -> Content) {
        self.init(selection: selection, content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: ImageResource, selection: Binding<SelectionValue>, @ViewBuilder content: () -> Content)
    where S: StringProtocol {
        self.init(selection: selection, content: content) { _MOSRotuloComImagem(title, image: image) }
    }
}

@available(macOS 14.0, *)
extension ControlGroup {
    public init<C>(_ titleKey: LocalizedStringKey, image: ImageResource, @ViewBuilder content: () -> C)
    where Content == LabeledControlGroupContent<C, _MOSRotuloComImagem>, C: View {
        self.init(content: content) { _MOSRotuloComImagem(titleKey, image: image) }
    }
    @_disfavoredOverload
    public init<C, S>(_ title: S, image: ImageResource, @ViewBuilder content: () -> C)
    where Content == LabeledControlGroupContent<C, _MOSRotuloComImagem>, C: View, S: StringProtocol {
        self.init(content: content) { _MOSRotuloComImagem(title, image: image) }
    }
}
