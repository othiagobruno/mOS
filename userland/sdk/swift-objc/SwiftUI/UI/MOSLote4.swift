// mOS — menuOrder(_:), navigationDestination(item:destination:), TextField(_:text:axis:) e WindowBackgroundShapeStyle
// com as assinaturas da Apple. O TextField com eixo vertical do mOS continua de uma linha (o texto não quebra).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import Foundation

@available(macOS 13.0, *)
extension View {
    /// A ordem dos itens dos menus de dentro.
    public func menuOrder(_ order: MenuOrder) -> some View {
        environment(\.menuOrder, order)
    }

    /// Empilha o destino enquanto `item` não é nil; voltar zera o item.
    public func navigationDestination<D, C>(item: Binding<D?>, @ViewBuilder destination: @escaping (D) -> C) -> some View
        where D: Hashable, C: View {
        let shown = Binding<Bool>(get: { item.wrappedValue != nil },
                                  set: { if !$0 { item.wrappedValue = nil } })
        return navigationDestination(isPresented: shown) {
            if let value = item.wrappedValue { destination(value) }
        }
    }
}

@available(macOS 13.0, *)
extension TextField where Label == Text {
    public init(_ titleKey: LocalizedStringKey, text: Binding<String>, axis: Axis) {
        self.init(titleKey, text: text)
    }

    public init(_ titleKey: LocalizedStringKey, text: Binding<String>, prompt: Text?, axis: Axis) {
        self.init(titleKey, text: text, prompt: prompt)
    }

    @_disfavoredOverload
    public init<S>(_ title: S, text: Binding<String>, axis: Axis) where S: StringProtocol {
        self.init(title, text: text)
    }
}

@available(macOS 13.0, *)
extension TextField {
    public init(text: Binding<String>, prompt: Text? = nil, axis: Axis, @ViewBuilder label: () -> Label) {
        self.init(text: text, prompt: prompt, label: label)
    }
}

/// O fundo de janela do sistema (no tema claro do mOS, o cinza claro das janelas).
@available(macOS 13.0, *)
public struct WindowBackgroundShapeStyle: ShapeStyle {
    public init() {}

    private static var color: Color { Color(red: 0.93, green: 0.93, blue: 0.93) }

    public func _apply(to shape: inout _ShapeStyle_Shape) {
        Self.color._apply(to: &shape)
    }

    public static func _apply(to type: inout _ShapeStyle_ShapeType) {
        Color._apply(to: &type)
    }
}

@available(macOS 13.0, *)
extension ShapeStyle where Self == WindowBackgroundShapeStyle {
    public static var windowBackground: WindowBackgroundShapeStyle { .init() }
}
#endif
