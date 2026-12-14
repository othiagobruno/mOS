// mOS: lote 30 do SwiftUI. Assinaturas do SDK em tipos comuns: os inits do WindowGroup com título e com valor padrão,
// os inits do NavigationLink com o destino por valor e com título, e as ações de seção.
public import Foundation
public import OpenSwiftUICore

// MARK: - WindowGroup

@available(macOS 11.0, *)
extension WindowGroup {
    public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: () -> Content) {
        self.init(Text(titleKey), content: content)
    }
    @_disfavoredOverload
    public init<S>(_ title: S, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(Text(title), content: content)
    }
}

/// As janelas abertas com um valor que, sem valor apresentado, começam com `defaultValue()`.
@available(macOS 13.0, *)
extension WindowGroup {
    nonisolated public init<D, C>(for type: D.Type = D.self, @ViewBuilder content: @escaping (Binding<D>) -> C,
                                  defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type) { (opcional: Binding<D?>) -> C in
            if opcional.wrappedValue == nil { opcional.wrappedValue = defaultValue() }
            return content(Binding<D>(get: { opcional.wrappedValue ?? defaultValue() }, set: { opcional.wrappedValue = $0 }))
        }
    }

    nonisolated public init<D, C>(id: String, for type: D.Type = D.self, @ViewBuilder content: @escaping (Binding<D>) -> C,
                                  defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type, content: content, defaultValue: defaultValue)
        self.id = id
    }

    @_disfavoredOverload
    nonisolated public init<D, C>(_ title: Text, for type: D.Type = D.self, @ViewBuilder content: @escaping (Binding<D>) -> C,
                                  defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type, content: content, defaultValue: defaultValue)
        self.title = title
    }

    @_disfavoredOverload
    nonisolated public init<D, C>(_ title: Text, id: String, for type: D.Type = D.self,
                                  @ViewBuilder content: @escaping (Binding<D>) -> C, defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type, content: content, defaultValue: defaultValue)
        self.title = title
        self.id = id
    }

    nonisolated public init<D, C>(_ titleKey: LocalizedStringKey, for type: D.Type = D.self,
                                  @ViewBuilder content: @escaping (Binding<D>) -> C, defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(titleKey), for: type, content: content, defaultValue: defaultValue)
    }

    nonisolated public init<D, C>(_ titleKey: LocalizedStringKey, id: String, for type: D.Type = D.self,
                                  @ViewBuilder content: @escaping (Binding<D>) -> C, defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(titleKey), id: id, for: type, content: content, defaultValue: defaultValue)
    }

    @_disfavoredOverload
    nonisolated public init<S, D, C>(_ title: S, for type: D.Type = D.self, @ViewBuilder content: @escaping (Binding<D>) -> C,
                                     defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, S: StringProtocol, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(title), for: type, content: content, defaultValue: defaultValue)
    }

    @_disfavoredOverload
    nonisolated public init<S, D, C>(_ title: S, id: String, for type: D.Type = D.self,
                                     @ViewBuilder content: @escaping (Binding<D>) -> C, defaultValue: @escaping () -> D)
        where Content == PresentedWindowContent<D, C>, S: StringProtocol, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(title), id: id, for: type, content: content, defaultValue: defaultValue)
    }
}

// MARK: - NavigationLink

@available(macOS 10.15, *)
extension NavigationLink where Label == Text {
    @available(macOS, deprecated: 100000.0)
    public init(_ titleKey: LocalizedStringKey, destination: Destination) {
        self.init(destination: destination) { Text(titleKey) }
    }
    @available(macOS, deprecated: 100000.0)
    @_disfavoredOverload
    public init<S>(_ title: S, destination: Destination) where S: StringProtocol {
        self.init(destination: destination) { Text(title) }
    }
    @available(macOS, deprecated: 13.0)
    public init(_ titleKey: LocalizedStringKey, destination: Destination, isActive: Binding<Bool>) {
        self.init(destination: destination, isActive: isActive) { Text(titleKey) }
    }
    @available(macOS, deprecated: 13.0)
    @_disfavoredOverload
    public init<S>(_ title: S, destination: Destination, isActive: Binding<Bool>) where S: StringProtocol {
        self.init(destination: destination, isActive: isActive) { Text(title) }
    }
    @available(macOS, deprecated: 13.0)
    public init<V>(_ titleKey: LocalizedStringKey, destination: Destination, tag: V, selection: Binding<V?>) where V: Hashable {
        self.init(destination: destination, tag: tag, selection: selection) { Text(titleKey) }
    }
    @available(macOS, deprecated: 13.0)
    @_disfavoredOverload
    public init<S, V>(_ title: S, destination: Destination, tag: V, selection: Binding<V?>)
    where S: StringProtocol, V: Hashable {
        self.init(destination: destination, tag: tag, selection: selection) { Text(title) }
    }
}

@available(macOS 13.0, *)
extension NavigationLink where Destination == Never {
    /// Com um valor codificável: o mesmo empilhamento, que também pode ir para a restauração do estado.
    public init<P>(value: P?, @ViewBuilder label: () -> Label) where P: Decodable, P: Encodable, P: Hashable {
        self.init(value: value as AnyHashable?, label: label)
    }
    public init<P>(_ titleKey: LocalizedStringKey, value: P?) where Label == Text, P: Hashable {
        self.init(value: value) { Text(titleKey) }
    }
    @_disfavoredOverload
    public init<S, P>(_ title: S, value: P?) where Label == Text, S: StringProtocol, P: Hashable {
        self.init(value: value) { Text(title) }
    }
    public init<P>(_ titleKey: LocalizedStringKey, value: P?) where Label == Text, P: Decodable, P: Encodable, P: Hashable {
        self.init(value: value) { Text(titleKey) }
    }
    @_disfavoredOverload
    public init<S, P>(_ title: S, value: P?) where Label == Text, S: StringProtocol, P: Decodable, P: Encodable, P: Hashable {
        self.init(value: value) { Text(title) }
    }
}
