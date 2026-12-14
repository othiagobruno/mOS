// mOS — o protocolo AccessibilityRotorContent do SwiftUI e o construtor dele. O mOS não tem leitor de tela com rotor:
// o conteúdo do rotor é aceito e não gera entradas.
public import OpenSwiftUICore

/// As entradas que o construtor do rotor recebe.
public struct _AccessibilityRotorEntryInputs {
    init() {}
}

/// As entradas que o construtor do rotor produz.
public struct _AccessibilityRotorEntryOutputs: Sendable {
    init() {}
}

/// O conteúdo de um rotor de acessibilidade: as entradas que o leitor de tela percorre.
@available(macOS 12.0, *)
@preconcurrency @MainActor public protocol AccessibilityRotorContent {
    nonisolated static func _makeEntries(content: _GraphValue<Self>, inputs: _AccessibilityRotorEntryInputs)
        -> _AccessibilityRotorEntryOutputs
    nonisolated static func _entryCount(inputs: _AccessibilityRotorEntryInputs) -> Int?
    associatedtype Body: AccessibilityRotorContent
    @AccessibilityRotorContentBuilder @MainActor @preconcurrency var body: Self.Body { get }
}

@available(macOS 12.0, *)
extension AccessibilityRotorContent {
    nonisolated public static func _makeEntries(content: _GraphValue<Self>, inputs: _AccessibilityRotorEntryInputs)
        -> _AccessibilityRotorEntryOutputs {
        _AccessibilityRotorEntryOutputs()
    }
    nonisolated public static func _entryCount(inputs: _AccessibilityRotorEntryInputs) -> Int? { 0 }
}

@available(macOS 12.0, *)
extension Never: AccessibilityRotorContent {}

@available(macOS 12.0, *)
extension Optional: AccessibilityRotorContent where Wrapped: AccessibilityRotorContent {
    @MainActor @preconcurrency public var body: Never { return fatalError() }
}

@available(macOS 12.0, *)
@resultBuilder public struct AccessibilityRotorContentBuilder {
    @inlinable public static func buildExpression<Content>(_ content: Content) -> Content where Content: AccessibilityRotorContent {
        content
    }
    @inlinable public static func buildBlock<Content>(_ content: Content) -> some AccessibilityRotorContent
        where Content: AccessibilityRotorContent {
        content
    }
    @inlinable public static func buildIf<Content>(_ content: Content?) -> some AccessibilityRotorContent
        where Content: AccessibilityRotorContent {
        content
    }
}
