// mOS: lote 34 do SwiftUI. Os inits do TextField com seleção, com eixo e com Formatter e texto de instrução.
// O campo do mOS é de uma linha e não expõe a seleção: o eixo vertical e a seleção não mudam o desenho.
public import Foundation
public import OpenSwiftUICore

@available(macOS 13.0, *)
extension TextField where Label == Text {
    @_disfavoredOverload
    public init<S>(_ title: S, text: Binding<String>, prompt: Text?, axis: Axis) where S: StringProtocol {
        self.init(title, text: text, prompt: prompt)
    }
}

@available(macOS 15.0, *)
extension TextField where Label == Text {
    public init(_ titleKey: LocalizedStringKey, text: Binding<String>, selection: Binding<TextSelection?>,
                prompt: Text? = nil, axis: Axis? = nil) {
        self.init(titleKey, text: text, prompt: prompt)
    }
    @_disfavoredOverload
    public init<S>(_ title: S, text: Binding<String>, selection: Binding<TextSelection?>,
                   prompt: Text? = nil, axis: Axis? = nil) where S: StringProtocol {
        self.init(title, text: text, prompt: prompt)
    }
}

@available(macOS 15.0, *)
extension TextField {
    public init(text: Binding<String>, selection: Binding<TextSelection?>, prompt: Text? = nil, axis: Axis? = nil,
                @ViewBuilder label: () -> Label) {
        self.init(text: text, prompt: prompt, label: label)
    }
}

@available(macOS 12.0, *)
extension TextField where Label == Text {
    public init<V>(_ titleKey: LocalizedStringKey, value: Binding<V>, formatter: Formatter, prompt: Text?) {
        self.init(value: value, formatter: formatter, prompt: prompt) { Text(titleKey) }
    }
    @_disfavoredOverload
    public init<S, V>(_ title: S, value: Binding<V>, formatter: Formatter, prompt: Text?) where S: StringProtocol {
        self.init(value: value, formatter: formatter, prompt: prompt) { Text(title) }
    }
}
